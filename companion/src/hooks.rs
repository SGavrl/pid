use crate::{home, model::*, send};
use serde_json::{json, Value};
use std::{
    env, fs,
    io::{self, Read, Write},
    path::{Path, PathBuf},
};

pub const PROVIDERS: [&str; 4] = ["codex", "claude", "opencode", "cursor"];
pub const LABELS: [&str; 4] = ["Codex CLI", "Claude Code", "OpenCode", "Cursor"];

pub fn provider_index(provider: &Provider) -> Option<usize> {
    match provider {
        Provider::Codex => Some(0),
        Provider::Claude => Some(1),
        Provider::OpenCode => Some(2),
        Provider::Cursor => Some(3),
        Provider::Custom => None,
    }
}
fn events(name: &str) -> &'static [&'static str] {
    match name {
        "codex" => &[
            "SessionStart",
            "UserPromptSubmit",
            "PreToolUse",
            "PermissionRequest",
            "PostToolUse",
            "SubagentStart",
            "SubagentStop",
            "Stop",
            "Interrupt",
        ],
        "claude" => &[
            "SessionStart",
            "UserPromptSubmit",
            "PreToolUse",
            "PermissionRequest",
            "PostToolUse",
            "PostToolUseFailure",
            "SubagentStart",
            "SubagentStop",
            "Stop",
            "StopFailure",
            "Interrupt",
            "SessionEnd",
        ],
        // Cursor pre-action events can fail closed. Only observe post-action events.
        "cursor" => &[
            "sessionStart",
            "postToolUse",
            "postToolUseFailure",
            "subagentStop",
            "stop",
            "sessionEnd",
        ],
        _ => &[],
    }
}
fn parse(name: &str, v: &Value, time: u64) -> Option<Event> {
    let provider = match name {
        "codex" => Provider::Codex,
        "claude" => Provider::Claude,
        "cursor" => Provider::Cursor,
        _ => return None,
    };
    let field = |k: &str| v[k].as_str().unwrap_or("");
    let hook = field("hook_event_name");
    if !events(name).contains(&hook) {
        return None;
    }
    let base = if name == "cursor" {
        field("conversation_id")
    } else {
        field("session_id")
    };
    if base.is_empty() || base.len() > 192 {
        return None;
    }
    let child = if name == "cursor" {
        field("subagent_id")
    } else {
        field("agent_id")
    };
    let (session, parent) = if !child.is_empty() {
        (
            format!("{:016x}", hash(&format!("{base}/{child}"))),
            base.into(),
        )
    } else if hook.to_lowercase().starts_with("subagent") {
        return None;
    } else {
        (base.to_owned(), String::new())
    };
    let repo = if name == "cursor" {
        v["workspace_roots"][0].as_str().unwrap_or("")
    } else {
        field("cwd")
    };
    let project = repo
        .trim_end_matches(['\\', '/'])
        .rsplit(['\\', '/'])
        .next()
        .unwrap_or("")
        .chars()
        .take(64)
        .collect();
    let (state, operation, inferred) = match hook {
        "SessionStart" | "sessionStart" => (State::Idle, Op::Session, false),
        "SubagentStart" => (State::Working, Op::Task, false),
        "UserPromptSubmit" => (State::Thinking, Op::Turn, true),
        "PermissionRequest" => (State::Waiting, Op::Permission, false),
        "StopFailure" => (State::Error, Op::Turn, false),
        "Stop" | "SubagentStop" | "subagentStop" | "stop" => match field("status") {
            "error" | "failed" => (State::Error, Op::Task, false),
            "aborted" | "cancelled" | "canceled" | "interrupted" => {
                (State::Idle, Op::Interrupted, false)
            }
            "completed" | "success" | "" => (
                State::Done,
                if hook.contains("ubagent") {
                    Op::Task
                } else {
                    Op::Turn
                },
                false,
            ),
            _ => (State::Unknown, Op::Task, true),
        },
        "Interrupt" | "sessionEnd" | "SessionEnd" => (State::Idle, Op::Interrupted, false),
        "PreToolUse" => match field("tool_name").to_ascii_lowercase().as_str() {
            "read" | "read_file" | "list_dir" => (State::Reading, Op::Files, false),
            "grep" | "glob" | "grep_files" => (State::Reading, Op::Search, false),
            "apply_patch" | "write" | "edit" | "multiedit" => (State::Working, Op::Editing, false),
            "bash" | "shell" | "exec_command" | "powershell" => (State::Working, Op::Shell, false),
            _ => (State::Working, Op::Tool, false),
        },
        // A tool returning or failing is not a completed or failed turn.
        _ => (State::Thinking, Op::Tool, true),
    };
    let key = ["tool_use_id", "tool_call_id", "turn_id", "generation_id"]
        .iter()
        .map(|k| field(k))
        .find(|s| !s.is_empty())
        .unwrap_or("");
    let event_id = if key.is_empty()
        || ((hook.contains("Tool") || hook == "PermissionRequest")
            && field("tool_use_id").is_empty()
            && field("tool_call_id").is_empty())
    {
        String::new()
    } else {
        format!("{:016x}", hash(&format!("{hook}:{key}")))
    };
    Some(Event {
        provider,
        session,
        parent,
        operation,
        project,
        state,
        inferred,
        time,
        seq: 0,
        tokens: None,
        event_id,
    })
}
pub fn handle(name: &str) {
    let time = now();
    let mut input = Vec::new();
    if io::stdin()
        .take(1024 * 1024 + 1)
        .read_to_end(&mut input)
        .is_ok()
        && input.len() <= 1024 * 1024
    {
        if let Ok(v) = serde_json::from_slice(input.strip_prefix(b"\xef\xbb\xbf").unwrap_or(&input))
        {
            if let Some(e) = parse(name, &v, time) {
                let _ = send(&e);
            }
        }
    }
    // Neutral response even for malformed payloads, and no stderr on a closed pipe.
    let _ = io::stdout().write_all(b"{}\n");
}
fn error(msg: &str) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidInput, msg)
}
pub fn path(name: &str) -> io::Result<PathBuf> {
    let base = |key: &str, default: &str| {
        env::var_os(key)
            .map(PathBuf::from)
            .unwrap_or_else(|| home().join(default))
    };
    let p = match name {
        "codex" => base("CODEX_HOME", ".codex").join("hooks.json"),
        "claude" => base("CLAUDE_CONFIG_DIR", ".claude").join("settings.json"),
        "cursor" => home().join(".cursor/hooks.json"),
        "opencode" => base("XDG_CONFIG_HOME", ".config").join("opencode/plugins/pid.js"),
        _ => return Err(error("Unknown provider")),
    };
    if !p.is_absolute() {
        return Err(error("Expected an absolute config path"));
    }
    Ok(p)
}
pub(crate) fn entry(name: &str, exe: &str, windows: bool) -> io::Result<Value> {
    if exe.contains(['\r', '\n', '"']) {
        return Err(error("Unsupported characters in application path"));
    }
    // Native Codex starts the user's PowerShell with -Command. A quoted
    // string alone evaluates to a path instead of invoking that executable.
    let q = if windows {
        format!("& '{}'", exe.replace('\'', "''"))
    } else {
        format!("'{}'", exe.replace('\'', "'\\''"))
    };
    let mut cmd = format!("{q} hook {name}");
    if windows && name == "codex" {
        // A pipeline waits for GUI-subsystem executables in Windows PowerShell.
        cmd.push_str(" | Out-Null");
    }
    Ok(match name {
        "cursor" => json!({"command":cmd,"timeout":2}),
        "claude" => {
            json!({"hooks":[{"type":"command","command":exe,"args":["hook","claude"],"timeout":2,"async":true}]})
        }
        "codex" => json!({"hooks":[{"type":"command","command":cmd,"timeout":5,"async":true,
            "statusMessage":"pid - update desk display"}]}),
        "opencode" => json!({"hooks":[{"type":"command","command":cmd,"timeout":2,"async":true}]}),
        _ => return Err(error("Unknown provider")),
    })
}
fn edit(mut doc: Value, name: &str, entry: &Value, original: Option<&Value>) -> io::Result<Value> {
    let install = original.is_none();
    if !doc.is_object() {
        return Err(error("Expected a JSON object"));
    }
    if name == "cursor" {
        if doc.get("version").is_none() && install {
            doc["version"] = json!(1);
        }
        if doc["version"] != 1 {
            return Err(error("Unsupported Cursor schema"));
        }
    }
    if doc.get("hooks").is_none() {
        if !install {
            return Ok(doc);
        }
        doc["hooks"] = json!({});
    }
    let hooks = doc["hooks"]
        .as_object_mut()
        .ok_or_else(|| error("Unsupported hooks schema"))?;
    for &key in events(name) {
        if !install && !hooks.contains_key(key) {
            continue;
        }
        let list = hooks
            .entry(key)
            .or_insert(json!([]))
            .as_array_mut()
            .ok_or_else(|| error("Expected a hook array"))?;
        if install {
            if !list.contains(entry) {
                list.push(entry.clone());
            }
        } else {
            let before = &original.unwrap()["hooks"][key];
            // Only remove an entry we inserted, even if a user already had
            // this exact command on another event or later added a duplicate.
            if before.as_array().is_some_and(|items| items.contains(entry)) {
                continue;
            }
            if let Some(index) = list.iter().position(|item| item == entry) {
                list.remove(index);
                if list.is_empty() && before.is_null() {
                    hooks.remove(key);
                }
            } else if name != "cursor" {
                // A provider can merge several commands into one group. Only
                // remove an exact child if it was absent before installation.
                let child = &entry["hooks"][0];
                let contains = |group: &Value| {
                    group["hooks"]
                        .as_array()
                        .is_some_and(|items| items.contains(child))
                };
                if !before
                    .as_array()
                    .is_some_and(|groups| groups.iter().any(contains))
                {
                    for group in list {
                        if let Some(items) = group.get_mut("hooks").and_then(Value::as_array_mut) {
                            if let Some(i) = items.iter().position(|item| item == child) {
                                items.remove(i);
                                break;
                            }
                        }
                    }
                }
            }
        }
    }
    if original.is_some_and(|v| v.get("hooks").is_none()) && hooks.is_empty() {
        doc.as_object_mut().unwrap().remove("hooks");
    }
    Ok(doc)
}
pub fn receipt(p: &Path) -> PathBuf {
    p.with_extension("pid-receipt")
}
pub(crate) fn read_optional(p: &Path, limit: u64) -> io::Result<Option<Vec<u8>>> {
    let file = match fs::File::open(p) {
        Ok(f) => f,
        Err(e) if e.kind() == io::ErrorKind::NotFound => return Ok(None),
        Err(e) => return Err(e),
    };
    let mut buf = Vec::new();
    file.take(limit + 1).read_to_end(&mut buf)?;
    if buf.len() as u64 > limit {
        return Err(error("File too large"));
    }
    Ok(Some(buf))
}

// A failed write must not leave behind a stale blocker. Only remove the
// temporary file that this operation successfully created.
pub(crate) fn replace(p: &Path, old: Option<&[u8]>, new: Option<&[u8]>) -> io::Result<()> {
    if p.is_symlink() {
        return Err(error("Symlink left untouched"));
    }
    let tmp = p.with_extension(format!("{}-{}.pid-writing", std::process::id(), now()));
    let mut created = false;
    let result = (|| {
        if let Some(data) = new {
            let mut options = fs::OpenOptions::new();
            options.write(true).create_new(true);
            #[cfg(unix)]
            {
                use std::os::unix::fs::OpenOptionsExt;
                options.mode(0o600);
            }
            let mut f = options.open(&tmp)?;
            created = true;
            f.write_all(data)?;
            f.sync_all()?;
        }
        if p.is_symlink() || read_optional(p, old.map_or(0, |v| v.len() as u64))?.as_deref() != old
        {
            return Err(error("File changed during update"));
        }
        if new.is_some() {
            fs::rename(&tmp, p)
        } else {
            fs::remove_file(p)
        }
    })();
    if created && result.is_err() {
        let _ = fs::remove_file(tmp);
    }
    result
}

#[derive(serde::Deserialize)]
#[serde(deny_unknown_fields)]
struct Receipt {
    before: Value,
    installed: u64,
    entry: Value,
    // Early releases did not include a provider field.
    #[serde(default)]
    provider: Option<String>,
}
fn parse_config(s: &str) -> io::Result<Value> {
    // Deserializing into Value directly silently keeps only the last duplicate
    // key. Refuse ambiguous documents before editing any provider settings.
    use serde::de::{Deserialize, Deserializer, Error, MapAccess, SeqAccess, Visitor};
    struct Unique(Value);
    struct Json;
    impl<'de> Deserialize<'de> for Unique {
        fn deserialize<D: Deserializer<'de>>(d: D) -> Result<Self, D::Error> {
            d.deserialize_any(Json)
        }
    }
    impl<'de> Visitor<'de> for Json {
        type Value = Unique;
        fn expecting(&self, f: &mut std::fmt::Formatter) -> std::fmt::Result {
            f.write_str("JSON with distinct keys")
        }
        fn visit_map<M: MapAccess<'de>>(self, mut map: M) -> Result<Unique, M::Error> {
            let mut obj = serde_json::Map::new();
            while let Some(key) = map.next_key::<String>()? {
                if obj.contains_key(&key) {
                    return Err(M::Error::custom("Duplicate JSON key. Files left untouched"));
                }
                obj.insert(key, map.next_value::<Unique>()?.0);
            }
            Ok(Unique(Value::Object(obj)))
        }
        fn visit_seq<A: SeqAccess<'de>>(self, mut seq: A) -> Result<Unique, A::Error> {
            let mut array = Vec::new();
            while let Some(Unique(v)) = seq.next_element()? {
                array.push(v);
            }
            Ok(Unique(Value::Array(array)))
        }
        fn visit_str<E>(self, v: &str) -> Result<Unique, E> {
            Ok(Unique(v.into()))
        }
        fn visit_unit<E>(self) -> Result<Unique, E> {
            Ok(Unique(Value::Null))
        }
        fn visit_bool<E>(self, v: bool) -> Result<Unique, E> {
            Ok(Unique(v.into()))
        }
        fn visit_i64<E>(self, v: i64) -> Result<Unique, E> {
            Ok(Unique(v.into()))
        }
        fn visit_u64<E>(self, v: u64) -> Result<Unique, E> {
            Ok(Unique(v.into()))
        }
        fn visit_f64<E>(self, v: f64) -> Result<Unique, E> {
            Ok(Unique(v.into()))
        }
    }
    Ok(serde_json::from_str::<Unique>(s.strip_prefix('\u{feff}').unwrap_or(s))?.0)
}

fn validate(record: &Receipt, name: &str) -> io::Result<()> {
    let invalid = || error("Unrecognized pid receipt. Files left untouched");
    if record.provider.as_deref().is_some_and(|n| n != name)
        || !(record.before.is_null() || record.before.is_string())
    {
        return Err(invalid());
    }
    let command = if name == "cursor" {
        &record.entry
    } else {
        &record.entry["hooks"][0]
    };
    let text = command["command"].as_str().ok_or_else(invalid)?;
    if text.is_empty()
        || (name == "claude" && command["args"] != json!(["hook", "claude"]))
        || (name != "claude"
            && !text.ends_with(&format!(" hook {name}"))
            && !(name == "codex" && text.ends_with(" hook codex | Out-Null")))
    {
        return Err(invalid());
    }
    if name == "opencode" {
        if !record.before.is_null() {
            return Err(invalid());
        }
    } else {
        let original = parse_config(record.before.as_str().unwrap_or("{}"))?;
        let installed = edit(original, name, &record.entry, None)?;
        if hash(&serde_json::to_string_pretty(&installed)?) != record.installed {
            return Err(invalid());
        }
    }
    Ok(())
}
fn change(p: &Path, name: &str, exe: &str, install: bool) -> io::Result<()> {
    let r = receipt(p);
    let plugin = name == "opencode";
    if !install && !r.try_exists()? {
        return Ok(());
    }
    if p.is_symlink() || r.is_symlink() {
        return Err(error("Symlink left untouched"));
    }
    let old = read_optional(p, 2097152)?
        .map(String::from_utf8)
        .transpose()
        .map_err(|_| error("Expected UTF-8"))?;
    if let Some(raw) = read_optional(&r, 8 * 1024 * 1024)? {
        let record: Receipt = serde_json::from_slice(&raw)?;
        validate(&record, name)?;
        if install {
            if old.is_none() || (!plugin && record.entry != entry(name, exe, cfg!(windows))?) {
                return Err(error(
                    "Remove the previous pid integration before reinstalling",
                ));
            }
            return Ok(());
        }
        if let Some(contents) = old.as_ref() {
            let restored = if record.installed == hash(contents) {
                record.before.as_str().map(String::from)
            } else if plugin {
                return Err(error("Modified plugin left untouched"));
            } else {
                let original = parse_config(record.before.as_str().unwrap_or("{}"))?;
                let current = parse_config(contents)?;
                let removed = edit(current.clone(), name, &record.entry, Some(&original))?;
                if current == removed {
                    Some(contents.clone())
                } else {
                    Some(serde_json::to_string_pretty(&removed)?)
                }
            };
            if restored.as_ref() != Some(contents) {
                replace(
                    p,
                    Some(contents.as_bytes()),
                    restored.as_deref().map(str::as_bytes),
                )?;
            }
        }
        return replace(&r, Some(&raw), None);
    }
    if !install {
        return Ok(());
    }
    if plugin && old.is_some() {
        return Err(error("pid.js already exists"));
    }
    let entry = entry(name, exe, cfg!(windows))?;
    let next = if plugin {
        include_str!("opencode.js").to_owned()
    } else {
        let v = parse_config(old.as_deref().unwrap_or("{}"))?;
        serde_json::to_string_pretty(&edit(v, name, &entry, None)?)?
    };
    if next.len() > 2097152 {
        return Err(error("Resulting config too large"));
    }
    fs::create_dir_all(p.parent().unwrap())?;
    let record = serde_json::to_vec(
        &json!({"provider":name,"before":old,"installed":hash(&next),"entry":entry}),
    )?;
    replace(&r, None, Some(&record))?;
    if let Err(e) = replace(p, old.as_deref().map(str::as_bytes), Some(next.as_bytes())) {
        let _ = replace(&r, Some(&record), None);
        return Err(e);
    }
    Ok(())
}
/// Only migrate the original cmd.exe template when the user confirms. Refuse
/// edited files rather than guessing which user entries should be replaced.
#[cfg(any(windows, test))]
fn legacy_codex(path: &Path, exe: &str, apply: bool) -> io::Result<bool> {
    let backup = receipt(path);
    let Some(raw) = read_optional(&backup, 8 * 1024 * 1024)? else {
        return Ok(false);
    };
    let old: Receipt = serde_json::from_slice(&raw)?;
    let legacy = json!({"hooks":[{"type":"command","command":format!("\"{exe}\" hook codex"),"timeout":2,"async":true}]});
    if old.entry != legacy {
        return Ok(false);
    }
    validate(&old, "codex")?;
    if !apply {
        return Ok(true);
    }
    let original = parse_config(old.before.as_str().unwrap_or("{}"))?;
    let previous = serde_json::to_vec_pretty(&edit(original.clone(), "codex", &legacy, None)?)?;
    if path.is_symlink()
        || backup.is_symlink()
        || read_optional(path, 2097152)?.as_deref() != Some(&previous)
    {
        return Err(error("Codex hooks changed since setup. Files left untouched. Review /hooks, then turn Codex CLI off and back on in pid to refresh it."));
    }
    let next = entry("codex", exe, true)?;
    let updated = serde_json::to_string_pretty(&edit(original, "codex", &next, None)?)?;
    if updated.len() > 2097152 {
        return Err(error("Resulting config too large"));
    }
    let record = serde_json::to_vec(&json!({"provider":"codex", "before":old.before,
                                            "installed":hash(&updated), "entry":next}))?;
    replace(&backup, Some(&raw), Some(&record))?;
    if let Err(e) = replace(path, Some(&previous), Some(updated.as_bytes())) {
        replace(&backup, Some(&record), Some(&raw))?;
        return Err(e);
    }
    Ok(true)
}

#[cfg(windows)]
pub fn update_codex(apply: bool) -> io::Result<bool> {
    legacy_codex(
        &path("codex")?,
        env::current_exe()?
            .to_str()
            .ok_or_else(|| error("Application path"))?,
        apply,
    )
}

pub fn configure(name: &str, install: bool) -> io::Result<()> {
    change(
        &path(name)?,
        name,
        env::current_exe()?
            .to_str()
            .ok_or_else(|| error("Application path"))?,
        install,
    )
}
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn windows_upgrade_only_replaces_owned_hooks_with_consent() {
        let dir = env::temp_dir().join(format!("pid-upgrade-{}-{}", std::process::id(), now()));
        fs::create_dir(&dir).unwrap();
        let file = dir.join("hooks.json");
        let backup = receipt(&file);
        let exe = r"C:\Users\Pat's PC\pid.exe";
        let input = "{ \"hooks\": { \"Stop\": [{\"hooks\": [{\"command\": \"existing\"}]}] } }";
        let legacy = json!({"hooks":[{"type":"command","command":format!("\"{exe}\" hook codex"),"timeout":2,"async":true}]});
        let previous = serde_json::to_string_pretty(
            &edit(parse_config(input).unwrap(), "codex", &legacy, None).unwrap(),
        )
        .unwrap();
        let raw = serde_json::to_vec(
            &json!({"provider":"codex","before":input,"installed":hash(&previous),"entry":legacy}),
        )
        .unwrap();
        fs::write(&backup, &raw).unwrap();
        fs::write(&file, &previous).unwrap();
        assert!(legacy_codex(&file, exe, false).unwrap());
        assert_eq!(fs::read_to_string(&file).unwrap(), previous);
        assert!(!legacy_codex(&file, "other.exe", true).unwrap());
        let changed = format!("{previous} ");
        fs::write(&file, &changed).unwrap();
        assert!(legacy_codex(&file, exe, true).is_err());
        assert_eq!(fs::read_to_string(&file).unwrap(), changed);
        assert_eq!(fs::read(&backup).unwrap(), raw);
        fs::write(&file, &previous).unwrap();
        assert!(legacy_codex(&file, exe, true).unwrap());
        assert!(!legacy_codex(&file, exe, false).unwrap());
        let now = parse_config(&fs::read_to_string(&file).unwrap()).unwrap();
        assert_eq!(now["hooks"]["Stop"][0]["hooks"][0]["command"], "existing");
        for k in events("codex") {
            assert_eq!(
                now["hooks"][*k].as_array().unwrap().last().unwrap(),
                &entry("codex", exe, true).unwrap()
            );
        }
        change(&file, "codex", exe, false).unwrap();
        assert_eq!(fs::read_to_string(&file).unwrap(), input);
        assert!(!backup.exists());
        fs::remove_dir_all(dir).unwrap();
    }

    #[test]
    fn redaction() {
        for provider in ["codex", "claude"] {
            let payload = json!({"session_id":"s","agent_id":"c","hook_event_name":"PreToolUse","tool_name":"Read","cwd":"C:\\secret\\project","prompt":"private","tool_input":{"path":"secret"}});
            let event = parse(provider, &payload, 10).unwrap();
            let output = serde_json::to_string(&event).unwrap();
            assert!(!output.contains("private") && !output.contains("secret"));
            assert_eq!(event.state, State::Reading);
            assert_eq!(event.parent, "s");
            let mut v = payload;
            v["hook_event_name"] = json!("SubagentStop");
            assert_eq!(parse(provider, &v, 12).unwrap().state, State::Done);
            v["hook_event_name"] = json!("PermissionRequest");
            assert_eq!(parse(provider, &v, 14).unwrap().state, State::Waiting);
        }
        assert!(parse(
            "cursor",
            &json!({"conversation_id":"test","hook_event_name":"preToolUse"}),
            42
        )
        .is_none());
    }
    #[test]
    fn paths_and_merge() {
        let exe = r"C:\Users\O'Brien\a b\pid.exe";
        assert!(entry("cursor", exe, true).unwrap()["command"]
            .as_str()
            .unwrap()
            .contains("O''Brien"));
        assert_eq!(
            entry("claude", exe, true).unwrap()["hooks"][0]["command"],
            exe
        );
        let codex = &entry("codex", exe, true).unwrap()["hooks"][0];
        assert_eq!(
            codex["command"],
            r"& 'C:\Users\O''Brien\a b\pid.exe' hook codex | Out-Null"
        );
        assert_eq!(codex["statusMessage"], "pid - update desk display");
        let tmp = env::temp_dir().join(format!("pid-test-{}-{}", std::process::id(), now()));
        fs::create_dir(&tmp).unwrap();
        let file = tmp.join("settings.json");
        let orig = r#"{ "hooks":{"Stop":[{"hooks":[{"command":"keep"}]}]}, "other":true }"#;
        for name in PROVIDERS {
            if name != "opencode" {
                fs::write(&file, orig).unwrap();
            }
            change(&file, name, exe, true).unwrap();
            let installed = fs::read(&file).unwrap();
            change(&file, name, exe, true).unwrap();
            assert_eq!(fs::read(&file).unwrap(), installed);
            change(&file, name, exe, false).unwrap();
            if name != "opencode" {
                assert_eq!(fs::read_to_string(&file).unwrap(), orig);
                fs::remove_file(&file).unwrap();
            }
        }
        fs::write(&file, orig).unwrap();
        change(&file, "codex", exe, true).unwrap();
        let mut v: Value = serde_json::from_slice(&fs::read(&file).unwrap()).unwrap();
        v["user"] = json!(true);
        fs::write(&file, v.to_string()).unwrap();
        change(&file, "codex", exe, false).unwrap();
        let v: Value = serde_json::from_slice(&fs::read(&file).unwrap()).unwrap();
        assert!(v["user"] == true && v["hooks"]["Stop"].as_array().unwrap().len() == 1);
        fs::write(&file, "bad JSON").unwrap();
        assert!(change(&file, "claude", exe, true).is_err());
        assert_eq!(fs::read_to_string(&file).unwrap(), "bad JSON");
        fs::remove_dir_all(tmp).unwrap();
    }

    #[test]
    fn duplicate_keys_do_not_discard_a_users_settings() {
        for duplicate in [
            r#"{"hooks":{"Stop":[1]},"hooks":{"Stop":[2]}}"#,
            r#"{"extra":[{"setting":false,"se\u0074ting":true}]}"#,
        ] {
            assert!(parse_config(duplicate).is_err());
        }
        let distinct = r#"{"extra":[{"setting":false},{"setting":true}],"n":1.5,"a":null}"#;
        assert_eq!(
            parse_config(distinct).unwrap(),
            serde_json::from_str::<Value>(distinct).unwrap()
        );
    }

    #[test]
    fn preserves_siblings_added_to_an_installed_group() {
        let own = entry("codex", "pid.exe", cfg!(windows)).unwrap();
        let before = json!({});
        let mut doc = edit(before.clone(), "codex", &own, None).unwrap();
        let sibling = json!({"type":"command","command":"other"});
        doc["hooks"]["Stop"][0]["hooks"]
            .as_array_mut()
            .unwrap()
            .push(sibling.clone());
        let after = edit(doc, "codex", &own, Some(&before)).unwrap();
        assert_eq!(after, json!({"hooks":{"Stop":[{"hooks":[sibling]}]}}));
    }

    #[test]
    fn receipt_is_required_and_removal_only_undoes_owned_changes() {
        let dir =
            env::temp_dir().join(format!("pid-receipt-test-{}-{}", std::process::id(), now()));
        fs::create_dir(&dir).unwrap();
        let file = dir.join("hooks.json");
        let r = receipt(&file);
        let exe = "pid.exe";
        let own = entry("codex", exe, cfg!(windows)).unwrap();
        let original = json!({"hooks":{"SessionStart":[own.clone()],"Stop":[]}});
        let contents = format!("\u{feff}{}", original);
        fs::write(&file, &contents).unwrap();
        for malformed in [
            "{}",
            "not json",
            r#"{"before":null,"installed":42,"entry":null}"#,
        ] {
            fs::write(&r, malformed).unwrap();
            for install in [false, true] {
                assert!(change(&file, "codex", exe, install).is_err());
                assert_eq!(fs::read_to_string(&file).unwrap(), contents);
                assert_eq!(fs::read_to_string(&r).unwrap(), malformed);
            }
        }
        fs::remove_file(&r).unwrap();
        change(&file, "codex", exe, true).unwrap();
        let mut user: Value = serde_json::from_slice(&fs::read(&file).unwrap()).unwrap();
        user["other"] = json!(123);
        user["hooks"]["PreToolUse"]
            .as_array_mut()
            .unwrap()
            .push(own.clone());
        fs::write(&file, user.to_string()).unwrap();
        change(&file, "codex", exe, false).unwrap();
        let after: Value = serde_json::from_slice(&fs::read(&file).unwrap()).unwrap();
        assert_eq!(
            after,
            json!({"other":123,"hooks":{"SessionStart":[own.clone()],"PreToolUse":[own],"Stop":[]}})
        );
        assert!(!r.exists());
        fs::remove_dir_all(dir).unwrap();
    }
}
