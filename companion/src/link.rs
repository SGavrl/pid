use crate::model::{now, Engine};
use serialport::{SerialPort, SerialPortType};
use std::{
    io::{self, Write},
    time::{Duration, Instant},
};
pub const HELLO: &str = "PID1|HELLO|snapshot,heartbeat\n";
const DEVICE: &str = "PID1|DEVICE|pid-43b|24|snapshot,heartbeat";
// Only the wall-clock reading crosses USB. Let the OS apply its time zone and DST.
#[cfg(windows)]
fn local_time() -> Option<u32> {
    use windows_sys::Win32::{Foundation::SYSTEMTIME, System::SystemInformation::GetLocalTime};
    let mut t = std::mem::MaybeUninit::<SYSTEMTIME>::uninit();
    // SAFETY: GetLocalTime initializes the caller-owned SYSTEMTIME before returning.
    let t = unsafe {
        GetLocalTime(t.as_mut_ptr());
        t.assume_init()
    };
    Some(u32::from(t.wHour) * 3600 + u32::from(t.wMinute) * 60 + u32::from(t.wSecond))
}
#[cfg(unix)]
fn local_time() -> Option<u32> {
    let seconds = libc::time_t::try_from(now() / 1000).ok()?;
    let mut t = std::mem::MaybeUninit::<libc::tm>::uninit();
    // SAFETY: localtime_r writes to our private tm and returns null on failure.
    let t = unsafe {
        if libc::localtime_r(&seconds, t.as_mut_ptr()).is_null() {
            return None;
        }
        t.assume_init()
    };
    u32::try_from(t.tm_hour * 3600 + t.tm_min * 60 + t.tm_sec).ok()
}

fn send_clock(out: &mut impl Write) -> io::Result<()> {
    if let Some(seconds) = local_time().filter(|&s| s < 86400) {
        out.write_all(format!("PID1|TIME|{seconds}\n").as_bytes())?;
    }
    Ok(())
}

fn receives(p: &mut dyn SerialPort, expected: &str) -> bool {
    let start = Instant::now();
    // The 4.3B panel and touch initialization can take almost a second on
    // a cold connection. Keep the tighter timeout once the device is running.
    let timeout = Duration::from_millis(if expected == DEVICE { 1600 } else { 400 });
    let mut line = Vec::with_capacity(240);
    while start.elapsed() < timeout {
        let mut b = [0; 64];
        match p.read(&mut b) {
            Ok(n) => {
                for &ch in &b[..n] {
                    if ch == b'\n' {
                        if line == expected.as_bytes() {
                            return true;
                        }
                        line.clear();
                    } else if line.len() < 240 {
                        line.push(ch)
                    }
                }
            }
            Err(e) if e.kind() == io::ErrorKind::TimedOut => (),
            Err(_) => return false,
        }
    }
    false
}
#[derive(Default)]
pub struct Link {
    port: Option<Box<dyn SerialPort>>,
    last_probe: u64,
    pub name: String,
    seq: u32,
    last_beat: u64,
}
impl Link {
    pub fn connected(&self) -> bool {
        self.port.is_some()
    }
    fn probe(&mut self, configured: &Option<String>, time: u64) {
        if time.abs_diff(self.last_probe) < 3000 {
            return;
        }
        self.last_probe = time;
        let ports = match configured {
            Some(name) => vec![name.clone()],
            None => serialport::available_ports()
                .unwrap_or_default()
                .into_iter()
                .filter_map(|p| match p.port_type {
                    SerialPortType::UsbPort(u) if u.vid == 0x303a && u.pid == 0x1001 => {
                        Some(p.port_name)
                    }
                    _ => None,
                })
                .collect(),
        };
        for name in ports {
            if let Ok(mut port) = serialport::new(&name, 115200)
                .timeout(Duration::from_millis(80))
                // Clearing DTR while RTS is asserted resets USB Serial/JTAG
                // on the ESP32-S3. Repeated probes can then keep rebooting it.
                .preserve_dtr_on_open()
                .open()
            {
                if port.write_all(HELLO.as_bytes()).is_ok() && receives(&mut *port, DEVICE) {
                    self.port = Some(port);
                    self.name = name;
                    self.seq = 0;
                    self.last_beat = 0;
                    break;
                }
            }
        }
    }
    pub fn update(&mut self, e: &Engine, mock: bool, changed: bool) -> io::Result<()> {
        let time = now();
        if !mock && self.port.is_none() {
            self.probe(&e.config.port, time);
        }
        let gap = time.abs_diff(self.last_beat);
        // A suspended mock receiver also enforces the eight-second link timeout.
        if mock && (gap >= 8000 || self.seq == u32::MAX) {
            self.seq = 0;
        }
        if !mock && self.seq == u32::MAX {
            self.port = None;
            self.name.clear();
            self.seq = 0;
            return Ok(());
        }
        let beat = gap >= 2000;
        if !beat && !changed {
            return Ok(());
        }
        if beat {
            self.last_beat = time;
        }
        self.seq = self.seq.wrapping_add(1);
        if mock {
            let mut out = io::stdout().lock();
            if self.seq == 1 {
                out.write_all(HELLO.as_bytes())?;
            }
            if beat {
                out.write_all(b"PID1|PING\n")?;
                send_clock(&mut out)?;
            }
            out.write_all(e.snapshot(self.seq, time).as_bytes())?;
            out.flush()?;
        } else if let Some(p) = self.port.as_mut() {
            if (beat
                && (p.write_all(b"PID1|PING\n").is_err()
                    || !receives(&mut **p, "PID1|PONG")
                    || send_clock(p).is_err()))
                || p.write_all(e.snapshot(self.seq, time).as_bytes()).is_err()
            {
                self.port = None;
                self.name.clear();
            }
        }
        Ok(())
    }
}
