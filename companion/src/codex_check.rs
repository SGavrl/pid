//! Explicit local CLI check. The only app-server requests are initialize and
//! hooks/list. Never start a conversation, change trust or log raw responses.
use crate::hooks;
use serde_json::{json, Value};
use std::{
    env,
    io::{self, BufRead, BufReader, Read, Write},
    path::Path,
    process::{Command, Stdio},
    sync::mpsc,
    thread,
    time::Duration,
};

fn unavailable() -> io::Error {
    io::Error::other(
        "Codex did not return its hook list. Check your CLI version and open /hooks in Codex.",
    )
}

fn response(input: &mut impl BufRead, id: u32) -> io::Result<Value> {
    for _ in 0..32 {
        let mut line = Vec::new();
        input.take(2_097_153).read_until(b'\n', &mut line)?;
        if line.is_empty() || line.len() > 2_097_152 {
            return Err(unavailable());
        }
        let mut v: Value = serde_json::from_slice(&line).map_err(|_| unavailable())?;
        if v["id"] == id {
            return if v["result"].is_object() {
                Ok(v["result"].take())
            } else {
                Err(unavailable())
            };
        }
    }
    Err(unavailable())
}

fn summary(info: &Value, expected: &str) -> io::Result<String> {
    let rows = info["data"][0]["hooks"]
        .as_array()
        .ok_or_else(unavailable)?;
    let mut ready = 0;
    let mut review = 0;
    let mut disabled = 0;
    let mut prompt = false;
    for h in rows
        .iter()
        .filter(|h| h["command"] == expected && h["source"] == "user")
    {
        if h["enabled"] != true {
            disabled += 1;
        } else if h["trustStatus"] != "trusted" && h["trustStatus"] != "managed" {
            review += 1;
        } else {
            ready += 1;
            prompt |= h["eventName"] == "userPromptSubmit";
        }
    }
    let advice = if review != 0 {
        "In /hooks, review the pid entries, starting with UserPromptSubmit. Trust only the commands you recognize."
    } else if disabled != 0 {
        "In /hooks, enable the pid entries you want to use."
    } else if ready != 9 || !prompt {
        "Check that pid and Codex use the same Windows account and CODEX_HOME. Refresh Codex CLI from the tray and review /hooks."
    } else {
        "All nine hooks are ready. Send a new prompt in a fresh Codex session and reopen the tray menu to check the event count."
    };
    Ok(format!("Codex user hooks for this copy of pid\n\nReady  {ready}     Review  {review}     Disabled  {disabled}\n\n{advice}"))
}

pub fn inspect(cli: &Path) -> io::Result<String> {
    if !cli.is_absolute() {
        return Err(unavailable());
    }
    let exe = env::current_exe()?;
    let dir = exe.parent().ok_or_else(unavailable)?;
    let expected = hooks::entry(
        "codex",
        exe.to_str().ok_or_else(unavailable)?,
        cfg!(windows),
    )?["hooks"][0]["command"]
        .as_str()
        .ok_or_else(unavailable)?
        .to_owned();
    let mut cmd = Command::new(cli);
    #[cfg(windows)]
    {
        use std::os::windows::process::CommandExt;
        cmd.creation_flags(0x08000000); // CREATE_NO_WINDOW
    }
    let mut child = cmd
        .current_dir(dir)
        .args([
            "app-server",
            "--disable",
            "plugins",
            "-c",
            "analytics.enabled=false",
            "-c",
            "check_for_update_on_startup=false",
        ])
        .env("GIT_ALLOW_PROTOCOL", "file")
        .stdin(Stdio::piped())
        .stdout(Stdio::piped())
        .stderr(Stdio::null())
        .spawn()?;
    let mut input = BufReader::new(child.stdout.take().unwrap());
    let mut out = child.stdin.take().unwrap();
    let cwd = dir.to_owned();
    let (tx, rx) = mpsc::channel();
    thread::spawn(move || {
        let mut inspect = || -> io::Result<String> {
            writeln!(
                out,
                "{}",
                json!({"id":1,"method":"initialize","params":{"clientInfo":{"name":"pid_display","version":env!("CARGO_PKG_VERSION")},"capabilities":{"experimentalApi":true}}})
            )?;
            response(&mut input, 1)?;
            writeln!(out, "{}", json!({"method":"initialized"}))?;
            writeln!(
                out,
                "{}",
                json!({"id":2,"method":"hooks/list","params":{"cwds":[cwd]}})
            )?;
            summary(&response(&mut input, 2)?, &expected)
        };
        let _ = tx.send(inspect());
    });
    let result = rx.recv_timeout(Duration::from_secs(12));
    let _ = child.kill();
    let _ = child.wait();
    result.map_err(|_| unavailable())?
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn summary_excludes_other_commands_and_private_fields() {
        let mock = json!({"data":[{"hooks":[
            {"command":"mine","source":"user","enabled":true,"trustStatus":"trusted"},
            {"command":"mine","source":"user","enabled":true,"trustStatus":"modified"},
            {"command":"mine","source":"user","enabled":false,"trustStatus":"trusted"},
            {"command":"secret","source":"user","enabled":true,"trustStatus":"trusted"}
        ]}]});
        let s = summary(&mock, "mine").unwrap();
        assert!(s.contains("Ready  1     Review  1     Disabled  1"));
        assert!(!s.contains("secret"));
        assert!(summary(&json!({}), "mine").is_err());
    }
}
