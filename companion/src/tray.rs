// All windows and menus are created and destroyed on the message thread.
use super::*;
use std::{
    mem::{size_of, zeroed},
    process::Command,
    ptr::{null, null_mut},
};
use windows_sys::Win32::{
    Foundation::*,
    System::{LibraryLoader::GetModuleHandleW, Registry::*},
    UI::{Shell::*, WindowsAndMessaging::*},
};
const ICON: u32 = WM_APP + 7;
const RETRY_ICON: usize = 42;
const RUN: &str = r"Software\Microsoft\Windows\CurrentVersion\Run";
const TITLE: &str = "pid • night shift";
fn wide(s: &str) -> Vec<u16> {
    s.encode_utf16().chain([0]).collect()
}
fn message(s: &str, style: u32) -> i32 {
    unsafe {
        MessageBoxW(
            null_mut(),
            wide(s).as_ptr(),
            wide(TITLE).as_ptr(),
            style | MB_SETFOREGROUND,
        )
    }
}
fn login() -> bool {
    unsafe {
        let mut size = 0;
        RegGetValueW(
            HKEY_CURRENT_USER,
            wide(RUN).as_ptr(),
            wide("pidNightShift").as_ptr(),
            RRF_RT_REG_SZ,
            null_mut(),
            null_mut(),
            &mut size,
        ) == 0
    }
}
pub fn set_login(on: bool) -> io::Result<()> {
    let k = wide(RUN);
    let v = wide("pidNightShift");
    let status = unsafe {
        if on {
            let cmd = wide(&format!("\"{}\"", std::env::current_exe()?.display()));
            RegSetKeyValueW(
                HKEY_CURRENT_USER,
                k.as_ptr(),
                v.as_ptr(),
                REG_SZ,
                cmd.as_ptr().cast(),
                (cmd.len() * 2) as u32,
            )
        } else {
            RegDeleteKeyValueW(HKEY_CURRENT_USER, k.as_ptr(), v.as_ptr())
        }
    };
    if status == 0 || (!on && status == ERROR_FILE_NOT_FOUND) {
        Ok(())
    } else {
        Err(io::Error::from_raw_os_error(status as i32))
    }
}
unsafe fn notify(hwnd: HWND, add: bool) {
    let mut data: NOTIFYICONDATAW = zeroed();
    data.cbSize = size_of::<NOTIFYICONDATAW>() as u32;
    data.hWnd = hwnd;
    data.uID = 1;
    if !add {
        KillTimer(hwnd, RETRY_ICON);
        Shell_NotifyIconW(NIM_DELETE, &data);
        return;
    }
    let mut pixels = [0xff191525u32; 256];
    for y in 0..16 {
        for x in 0..16 {
            if (3..=11).contains(&y)
                && (x == 7 - (y as i32 - 7).unsigned_abs() as usize
                    || x == 8 - (y as i32 - 7).unsigned_abs() as usize)
            {
                pixels[y * 16 + x] = 0xff89efbf;
            }
            if y >= 10 && y <= 11 && x >= 9 && x <= 13 {
                pixels[y * 16 + x] = 0xffffbd51;
            }
        }
    }
    data.hIcon = CreateIcon(
        GetModuleHandleW(null()),
        16,
        16,
        1,
        32,
        [0u8; 32].as_ptr(),
        pixels.as_ptr().cast(),
    );
    data.uFlags = NIF_MESSAGE | NIF_TIP | NIF_ICON;
    data.uCallbackMessage = ICON;
    let tip = wide(TITLE);
    data.szTip[..tip.len()].copy_from_slice(&tip);
    // Explorer can still be starting during a login launch.
    if Shell_NotifyIconW(NIM_ADD, &data) != 0 || Shell_NotifyIconW(NIM_MODIFY, &data) != 0 {
        KillTimer(hwnd, RETRY_ICON);
    } else {
        SetTimer(hwnd, RETRY_ICON, 3000, None);
    }
    DestroyIcon(data.hIcon);
}
fn installed(name: &str) -> bool {
    hooks::path(name).is_ok_and(|p| hooks::receipt(&p).exists())
}
fn review_codex() {
    message("Restart Codex. Open /hooks and review the nine entries called 'pid - update desk display'.\n\nTrust the ones pointing to your installed pid.exe. Send a new prompt, then reopen the tray menu to check the event count.", MB_OK | MB_ICONINFORMATION);
}
fn offer_update() -> io::Result<bool> {
    if !hooks::update_codex(false)? {
        return Ok(false);
    }
    let path = hooks::path("codex")?;
    if message(&format!("Update pid's Codex hooks for PowerShell?\n\nThis replaces the nine older pid commands in {}. Other hooks are preserved. You will need to review pid again in /hooks.",path.display()),MB_YESNO|MB_DEFBUTTON2)==IDYES {
        if !hooks::update_codex(true)? {
            return Err(io::Error::other("Codex configuration changed. Please check the tray menu again."));
        }
        review_codex();
    }
    Ok(true)
}
fn check_codex() -> io::Result<()> {
    if offer_update()? {
        return Ok(());
    }
    let variable =
        |key: &str, rel: &str| std::env::var_os(key).map(|base| PathBuf::from(base).join(rel));
    let cli = [
        variable("LOCALAPPDATA", "Microsoft/WinGet/Links/codex.exe"),
        variable("ProgramFiles", "WinGet/Links/codex.exe"),
        variable("LOCALAPPDATA", "Programs/OpenAI/Codex/bin/codex.exe"),
    ].into_iter().flatten().find(|p|p.is_absolute() && p.is_file()).ok_or_else(||io::Error::other(
        "Could not find the WinGet or standalone Codex CLI. In your Codex terminal, open /hooks and review the pid entries."
    ))?;
    if message(&format!("Check which pid hooks Codex has loaded?\n\n{}\n\nThis starts the local CLI to list hooks. It sends no prompt and changes no permissions.",cli.display()),MB_YESNO|MB_DEFBUTTON2)==IDYES {
        std::thread::spawn(move || {
            match codex_check::inspect(&cli) {
                Ok(result) => { message(&result,MB_OK|MB_ICONINFORMATION); }
                Err(e) => { message(&e.to_string(),MB_OK|MB_ICONERROR); }
            }
        });
    }
    Ok(())
}
fn select(action: i32) -> io::Result<()> {
    match action {
        1..=4 => {
            let name = hooks::PROVIDERS[(action - 1) as usize];
            let enable = !installed(name);
            let path = hooks::path(name)?;
            let detail = if enable {
                "Add local activity hooks to"
            } else {
                "Remove pid activity hooks from"
            };
            if message(
                &format!(
                    "{detail} {}?\n\nRestart the agent after this change.",
                    path.display()
                ),
                MB_YESNO | MB_DEFBUTTON2,
            ) == IDYES
            {
                hooks::configure(name, enable)?;
                if name == "codex" && enable {
                    review_codex();
                }
            }
        }
        5 => set_login(!login())?,
        10 => check_codex()?,
        6 | 7 => {
            let program = PathBuf::from(
                std::env::var_os("SystemRoot").unwrap_or_else(|| "C:\\Windows".into()),
            )
            .join("System32/notepad.exe");
            Command::new(program)
                .arg(dir().join(if action == 6 {
                    "settings.json"
                } else {
                    "diagnostics.txt"
                }))
                .spawn()?;
        }
        8 => {
            read_config()?;
            RELOAD.store(true, Ordering::Release);
        }
        _ => (),
    }
    Ok(())
}
unsafe fn menu(hwnd: HWND) {
    let m = CreatePopupMenu();
    if m.is_null() {
        return;
    }
    let item = |id: usize, label: &str, checked: bool| {
        AppendMenuW(
            m,
            if checked { MF_CHECKED } else { MF_STRING },
            id,
            wide(label).as_ptr(),
        );
    };
    AppendMenuW(
        m,
        MF_GRAYED,
        0,
        wide(if ONLINE.load(Ordering::Relaxed) {
            "pid   •   Connected"
        } else {
            "pid   •   Waiting for USB"
        })
        .as_ptr(),
    );
    AppendMenuW(m, MF_SEPARATOR, 0, null());
    for (i, name) in hooks::LABELS.iter().enumerate() {
        let configured = installed(hooks::PROVIDERS[i]);
        let count = RECEIVED[i].load(Ordering::Relaxed);
        let label = match count {
            0 if configured => format!("{name}   ·   No events yet"),
            0 => name.to_string(),
            1 => format!("{name}   ·   1 event"),
            n => format!("{name}   ·   {n} events"),
        };
        item(i + 1, &label, configured);
    }
    AppendMenuW(m, MF_SEPARATOR, 0, null());
    item(5, "Launch at login", login());
    item(10, "Check Codex", false);
    item(6, "Edit settings", false);
    item(8, "Reload settings", false);
    item(7, "Diagnostics", false);
    item(9, "Quit", false);
    let mut pos: POINT = zeroed();
    GetCursorPos(&mut pos);
    SetForegroundWindow(hwnd);
    let action = TrackPopupMenu(
        m,
        TPM_RETURNCMD | TPM_RIGHTBUTTON,
        pos.x,
        pos.y,
        0,
        hwnd,
        null(),
    );
    DestroyMenu(m);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    if action == 9 {
        DestroyWindow(hwnd);
    } else if let Err(e) = select(action) {
        message(&format!("Could not apply the change.\n{e}"), MB_ICONERROR);
    }
}
unsafe extern "system" fn window(hwnd: HWND, msg: u32, w: WPARAM, l: LPARAM) -> LRESULT {
    match msg {
        ICON => {
            if matches!(l as u32, WM_RBUTTONUP | WM_LBUTTONUP) {
                menu(hwnd);
            }
            0
        }
        WM_TIMER if w == RETRY_ICON => {
            notify(hwnd, true);
            0
        }
        WM_ENDSESSION if w != 0 => {
            DestroyWindow(hwnd);
            0
        }
        WM_DESTROY => {
            notify(hwnd, false);
            STOP.store(true, Ordering::Relaxed);
            PostQuitMessage(0);
            0
        }
        _ if msg >= 0xc000 && msg == RegisterWindowMessageW(wide("TaskbarCreated").as_ptr()) => {
            notify(hwnd, true);
            0
        }
        _ => DefWindowProcW(hwnd, msg, w, l),
    }
}
pub fn run(socket: UdpSocket) -> io::Result<()> {
    fs::create_dir_all(dir())?;
    let settings = dir().join("settings.json");
    let new = !settings.exists();
    if new {
        fs::write(&settings, serde_json::to_vec_pretty(&Config::default())?)?;
    }
    unsafe {
        let class = wide("pid.NightShift");
        let mut wc: WNDCLASSW = zeroed();
        wc.hInstance = GetModuleHandleW(null());
        wc.lpszClassName = class.as_ptr();
        wc.lpfnWndProc = Some(window);
        if RegisterClassW(&wc) == 0 {
            return Err(io::Error::last_os_error());
        }
        let hwnd = CreateWindowExW(
            0,
            class.as_ptr(),
            wide(TITLE).as_ptr(),
            0,
            0,
            0,
            0,
            0,
            null_mut(),
            null_mut(),
            wc.hInstance,
            null(),
        );
        if hwnd.is_null() {
            return Err(io::Error::last_os_error());
        }
        notify(hwnd, true);
        // Do not leave a live-looking tray icon behind after the worker exits.
        let target = hwnd as usize;
        let worker = std::thread::spawn(move || {
            let result = serve(socket, false);
            if !STOP.load(Ordering::Relaxed) {
                PostMessageW(target as HWND, WM_CLOSE, 0, 0);
            }
            result
        });
        if new {
            message("Your office is ready.\n\nPlug in the display with a USB data cable. Click the green terminal icon near the clock and choose the agents you want to watch. Each integration asks before changing any files.\n\nEverything stays on this computer and your display.",MB_OK|MB_ICONINFORMATION);
        } else if installed("codex") {
            if let Err(e) = offer_update() {
                report(e);
            }
        }
        let mut msg = zeroed();
        loop {
            let result = GetMessageW(&mut msg, null_mut(), 0, 0);
            if result <= 0 {
                if result < 0 {
                    DestroyWindow(hwnd);
                }
                break;
            }
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
        STOP.store(true, Ordering::Relaxed);
        worker
            .join()
            .map_err(|_| io::Error::other("worker stopped"))?
    }
}
pub fn report(error: io::Error) {
    message(&error.to_string(), MB_ICONERROR);
}
