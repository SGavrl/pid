#![cfg_attr(windows, windows_subsystem = "windows")]
mod codex_check;
mod hooks;
mod model;
#[cfg(windows)]
mod tray;
static ONLINE: AtomicBool = AtomicBool::new(false);
static RELOAD: AtomicBool = AtomicBool::new(false);
mod link;
use model::{now, Config, Engine, Event, Stats};
use std::{
    fs,
    io::{self, Read},
    net::UdpSocket,
    path::{Path, PathBuf},
    sync::atomic::{AtomicBool, AtomicU64, Ordering},
    time::Duration,
};
const ENDPOINT: &str = "127.0.0.1:47431";
static STOP: AtomicBool = AtomicBool::new(false);
// Updated only for accepted events. Tray checkmarks describe installed
// integrations independently of these process-local observations.
static RECEIVED: [AtomicU64; hooks::PROVIDERS.len()] =
    [const { AtomicU64::new(0) }; hooks::PROVIDERS.len()];
fn home() -> PathBuf {
    PathBuf::from(
        std::env::var_os(if cfg!(windows) { "USERPROFILE" } else { "HOME" })
            .expect("Missing home directory"),
    )
}
fn dir() -> PathBuf {
    std::env::var_os("PID_HOME")
        .map(PathBuf::from)
        .unwrap_or_else(|| {
            std::env::var_os("LOCALAPPDATA")
                .map(PathBuf::from)
                .unwrap_or_else(|| home().join(".local/share"))
                .join("pid")
        })
}
fn send(e: &Event) -> io::Result<()> {
    let bytes = serde_json::to_vec(e)?;
    if bytes.len() > 1536 {
        return Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "Event too large",
        ));
    }
    let socket = UdpSocket::bind("127.0.0.1:0")?;
    socket.set_nonblocking(true)?;
    socket.send_to(&bytes, ENDPOINT)?;
    Ok(())
}
fn read_config() -> io::Result<Config> {
    let p = dir().join("settings.json");
    let Some(bytes) = hooks::read_optional(&p, 2 * 1024 * 1024)? else {
        return Ok(Config::default());
    };
    Ok(serde_json::from_slice(
        bytes.strip_prefix(b"\xef\xbb\xbf").unwrap_or(&bytes),
    )?)
}

struct History {
    path: PathBuf,
    last: Option<Vec<u8>>,
}
impl History {
    fn load(path: &Path) -> io::Result<(Self, Stats)> {
        let last = hooks::read_optional(path, 65536)?;
        let stats = match &last {
            Some(raw) => serde_json::from_slice(raw)?,
            None => Stats::default(),
        };
        Ok((
            Self {
                path: path.to_owned(),
                last,
            },
            stats,
        ))
    }
    fn save(&mut self, stats: &Stats) -> io::Result<()> {
        let bytes = serde_json::to_vec(stats)?;
        if self.last.as_ref() != Some(&bytes) {
            hooks::replace(&self.path, self.last.as_deref(), Some(&bytes))?;
            self.last = Some(bytes);
        }
        Ok(())
    }
}
fn serve(socket: UdpSocket, mock: bool) -> io::Result<()> {
    let d = dir();
    fs::create_dir_all(&d)?;
    let mut engine = Engine::default();
    engine.config = read_config().unwrap_or_else(|_| Config {
        private: true,
        ..Default::default()
    });
    let path = d.join("history.json");
    // Preserve unreadable histories. A fresh in-memory view is still useful.
    let mut history = History::load(&path).map(|(h, stats)| {
        engine.stats = stats;
        h
    });
    let mut history_ok = history.is_ok();
    let mut link = link::Link::default();
    // Receive an entire IPv4 datagram, then enforce our much smaller payload bound.
    // On Windows a truncated datagram otherwise aborts recv_from with WSAEMSGSIZE.
    let mut bytes = vec![0u8; 65536];
    let mut saved = now();
    let mut report = 0;
    socket.set_read_timeout(Some(Duration::from_millis(250)))?;
    let mut dirty = false;
    let mut last = 0;
    while !STOP.load(Ordering::Relaxed) {
        match socket.recv_from(&mut bytes) {
            Ok((n, addr)) if addr.ip().is_loopback() && n <= 1536 => {
                if let Ok(e) = serde_json::from_slice::<Event>(&bytes[..n]) {
                    let provider = hooks::provider_index(&e.provider);
                    if engine.accept(e, now()) {
                        dirty = true;
                        if let Some(index) = provider {
                            if RECEIVED[index].fetch_add(1, Ordering::Relaxed) == 0 {
                                report = 0;
                            }
                        }
                    }
                }
            }
            Ok(_) => (),
            Err(e)
                if matches!(
                    e.kind(),
                    io::ErrorKind::WouldBlock
                        | io::ErrorKind::TimedOut
                        | io::ErrorKind::Interrupted
                ) => {}
            Err(e) if e.raw_os_error() == Some(10054) => {}
            Err(e) => return Err(e),
        }
        let t = now();
        engine.advance(t);
        if RELOAD.swap(false, Ordering::Acquire) {
            if let Ok(cfg) = read_config() {
                engine.reconfigure(cfg);
                link = link::Link::default();
                dirty = true;
            }
        }
        if t.abs_diff(last) >= 100 {
            link.update(&engine, mock, dirty)?;
            if ONLINE.swap(link.connected(), Ordering::Relaxed) != link.connected() {
                report = 0;
            }
            dirty = false;
            last = t;
        }
        if t.abs_diff(saved) > 30000 {
            if let Ok(h) = &mut history {
                history_ok = h.save(&engine.stats).is_ok();
            }
            saved = t;
        }
        if t.abs_diff(report) > 10000 {
            let mut detail = format!(
                "pid {}\nDevice connected = {}\nPort = {}\nSessions in memory = {}\nHistory available = {history_ok}\nUpdated (Unix ms) = {t}\n\nAccepted events since pid started\n",
                env!("CARGO_PKG_VERSION"), link.connected(), link.name, engine.items.len()
            );
            for (name, count) in hooks::LABELS.iter().zip(&RECEIVED) {
                detail.push_str(&format!("{name} = {}\n", count.load(Ordering::Relaxed)));
            }
            let _ = fs::write(d.join("diagnostics.txt"), detail);
            report = t;
        }
    }
    history?.save(&engine.stats)
}
fn main() {
    let args: Vec<String> = std::env::args().collect();
    let action = args.get(1).map(String::as_str).unwrap_or("");
    match action {
        "check-codex" => {
            let Some(cli) = args.get(2) else {
                std::process::exit(2)
            };
            match codex_check::inspect(Path::new(cli)) {
                Ok(report) => println!("{report}"),
                Err(e) => {
                    eprintln!("{e}");
                    std::process::exit(1);
                }
            }
        }
        "unconfigure" => {
            // Keep the same instance lock as the tray until removal finishes.
            let Ok(_guard) = UdpSocket::bind(ENDPOINT) else {
                std::process::exit(1);
            };
            for name in hooks::PROVIDERS {
                if hooks::configure(name, false).is_err() {
                    std::process::exit(1)
                }
            }
            #[cfg(windows)]
            if tray::set_login(false).is_err() {
                std::process::exit(1)
            }
        }
        "hook" => hooks::handle(args.get(2).map(String::as_str).unwrap_or("")),
        "install" | "remove" => {
            if let Err(e) = hooks::configure(
                args.get(2).map(String::as_str).unwrap_or(""),
                action == "install",
            ) {
                eprintln!("{e}");
                std::process::exit(1);
            }
        }
        "emit" | "snapshot" => {
            let mut bytes = Vec::new();
            if io::stdin().take(1537).read_to_end(&mut bytes).is_err() || bytes.len() > 1536 {
                std::process::exit(2);
            }
            let Ok(e) = serde_json::from_slice::<Event>(&bytes) else {
                std::process::exit(2)
            };
            if action == "emit" {
                if !Engine::default().accept(e.clone(), now()) {
                    std::process::exit(2);
                }
                if send(&e).is_err() {
                    std::process::exit(1);
                }
            } else {
                let mut engine = Engine::default();
                engine.config = read_config().unwrap_or_else(|_| Config {
                    private: true,
                    ..Default::default()
                });
                let t = now();
                if !engine.accept(e, t) {
                    std::process::exit(2)
                }
                print!("{}{}", link::HELLO, engine.snapshot(1, t));
            }
        }
        "" | "serve" | "--stdout" => {
            let Ok(s) = UdpSocket::bind(ENDPOINT) else {
                return;
            };
            #[cfg(windows)]
            if action == "" {
                if let Err(e) = tray::run(s) {
                    tray::report(e);
                }
                return;
            }
            if let Err(e) = serve(s, action == "--stdout") {
                if e.kind() != io::ErrorKind::BrokenPipe {
                    eprintln!("{e}");
                    std::process::exit(1);
                }
            }
        }
        _ => std::process::exit(2),
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn history_never_overwrites_unreadable_or_changed_files() {
        let dir = std::env::temp_dir().join(format!("pid-stats-{}-{}", std::process::id(), now()));
        fs::create_dir(&dir).unwrap();
        let file = dir.join("history.json");
        let (mut h, mut stats) = History::load(&file).unwrap();
        stats.done = 123;
        h.save(&stats).unwrap();
        assert_eq!(History::load(&file).unwrap().1.done, 123);
        fs::write(&file, "broken").unwrap();
        assert!(History::load(&file).is_err());
        stats.done += 1;
        assert!(h.save(&stats).is_err());
        assert_eq!(fs::read(&file).unwrap(), b"broken");
        assert_eq!(fs::read_dir(&dir).unwrap().count(), 1);
        fs::remove_dir_all(&dir).unwrap();
    }
}
