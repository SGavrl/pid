# Windows and agent integrations

## Start once

Open the cloned repository or extract the entire ZIP. Run **Install.cmd** from its top folder. For portable use, run `windows\pid.exe` from a clone or `pid.exe` from the standalone Windows archive and keep it in a stable directory. The optional installer copies it to `%LOCALAPPDATA%\pid\bin`, creates a per-user Start menu entry and launches it. No administrator privileges or runtime installer should be needed. The executable and scripts are unsigned. Use a trusted build and verify release checksums.

Click the terminal icon near the clock. Check **Launch at login** to opt into the current user's Run key. Select a provider and review the proposed path before confirming. Restart that agent. A check indicates a local installation receipt, not proof that a particular provider loaded the hook. Codex also requires a trust review through `/hooks`. The companion does not read transcripts, launch providers, approve permissions or inspect running processes to estimate activity.

Uncheck each provider to remove its additions. Disable launch at login and quit before moving a portable binary. For the installed version quit pid and run `Uninstall.cmd` from the package or the installation directory. Removal stops if a companion is still running. The script calls `pid.exe unconfigure` to remove all registered integrations and the login entry, then removes pid files. For portable use, after disabling integrations and login you can delete the executable and the three files in `%LOCALAPPDATA%\pid` described below. Keep the original provider config paths and environment variables in place until removal.

## Check that your tools are connected

1. Quit Gift demo on the display if it is running. Look for **LINK** on the office screen and **Connected** in the Windows tray menu. Empty desks are normal before an event arrives.
2. Turn on **Codex CLI**, **Claude Code** and **OpenCode** individually from the tray. Each change asks for permission. Restart each client, including any long-running OpenCode server. Review the pid entries in Codex with `/hooks`. For Claude, use a workspace you trust with hooks enabled.
3. Reopen the tray menu and note the number beside each provider. A checkmark means pid installed its files. **No events yet** means the running companion has accepted zero events from that provider. Run a small task in each tool in turn, for example asking it to list the top-level files in a test project. Reopen the tray menu after each task. The corresponding count should increase. **Terminal** on the device shows the provider and the project label.
4. Counts start over when the companion restarts. They count accepted events, including idle events, rather than tasks. **Diagnostics** contains the same totals and refreshes on disk about every ten seconds. Close and reopen it to see changes. Counts can increase while USB is disconnected.

If only one count stays at zero, check that tool's trust, version and profile directory. A custom home environment variable must be visible to pid too. If all counts stay at zero, confirm the tools are running natively in the same Windows environment and the companion was open before the tasks began. WSL, SSH, containers and cloud agents use other environments. If counts increase with no visible activity, exit Gift demo and check **LINK** and the other floors. To update an older OpenCode integration, disable it and enable it again with the new executable, then restart OpenCode.

## Desktop apps

Enable each integration separately. Use the same Windows account as pid and a project on this computer. Then quit and reopen the app, including any server it keeps running. You can close the separate CLI terminal during a desktop test.

| App | How to test it |
|---|---|
| ChatGPT for Windows | Select **Codex** and **This computer** with native Windows. In [Settings → Hooks](https://learn.chatgpt.com/docs/hooks), check the pid entries. Ordinary ChatGPT messages are outside this integration. |
| Claude Desktop | Choose **Code**, open a trusted local project and send a task. [Local Code sessions](https://code.claude.com/docs/en/desktop) use the same hook settings as Claude Code CLI. |
| OpenCode Desktop | Restart its local Windows server so it discovers the [global plugin](https://opencode.ai/docs/plugins/). An idle signal means the agent stopped working. It does not confirm that a task succeeded. |

Note the provider's tray count before and after a new prompt. A higher count confirms that this instance delivered events. A local CLI check alone cannot verify a desktop session. A client connected to another machine, cloud environment or WSL instance can have a different hook configuration and network.

## Codex on Windows

An early Windows build wrote commands for cmd.exe. Native Codex can invoke them in PowerShell, where the old command failed even when it was trusted. Use the latest companion. The display needs no update.

1. Close Codex and quit pid from its tray menu. Update the clone with `git pull --ff-only` or extract the new ZIP. Run **Install.cmd**.
2. If asked to **Update pid's Codex hooks for PowerShell**, choose Yes to replace the earlier pid commands. The update leaves the rest of the configuration intact. If you declined, **Check Codex** offers the same update. If another app changed the file, pid declines to replace it. Review your changes, then turn **Codex CLI** off and back on in the tray to refresh pid's entries.
3. Run Codex as your usual Windows user. For a WinGet installation whose shortcut is missing from PATH, try `& "$env:LOCALAPPDATA\Microsoft\WinGet\Links\codex.exe"` in PowerShell.
4. Enter `/hooks` in Codex. Open an event such as **UserPromptSubmit**, then select **pid - update desk display**. Review the command. Expect `& '...\pid\bin\pid.exe' hook codex | Out-Null` for a standard installation. Verify the full path matches your copy. Use the individual trust action on each matching entry. The old trust applied to a different command.
5. In the tray select **Check Codex**. Confirm the CLI path. This asks your local WinGet or standalone CLI for its user hook list using a separate app-server process. pid makes no model request, starts no chat, and saves no hook list. The check counts only commands matching this installation. It cannot see a different user, a separate WSL profile or project-specific overrides. **Ready 9** confirms configuration. To verify delivery, start a fresh Codex session and ask it to list the files in a test folder. Reopen the tray and check that the Codex count increased.

If you installed the CLI elsewhere, use `/hooks` directly. No change to sandboxing, administrator permissions or the shared background server is required.

## Local settings

Choose **Edit settings**, save as UTF-8 JSON and select **Reload settings**. Example `%LOCALAPPDATA%\pid\settings.json`

```json
{
  "aliases": {"client-billing-service": "maple", "α": "alpha"},
  "private": false,
  "port": null
}
```

Use `private: true` to replace every repository label before USB transmission. A device privacy toggle independently hides labels on screen. The default label is the last component of the working directory, which can be a subdirectory. No upward filesystem search occurs. Aliases are exact, case-sensitive matches. Map Unicode names to short ASCII aliases. Other unsupported characters display as question marks. Desk labels fit nine characters and detail views show up to 32. A trailing tilde denotes truncation. A leading tilde marks an inferred state.

Leave `port` null for discovery. An explicit `"COM7"` selects that port for probes. Only an exact device identity reply enables snapshots. The tray's Diagnostics command opens `diagnostics.txt` with connection, port, session count and update time. `history.json` holds aggregate statistics. If Diagnostics says `History available = false`, check the file and its permissions. pid keeps counting in memory and protects an unreadable or externally changed history file from overwrite. PID_HOME can redirect this directory for isolated testing. Linux uses ~/.local/share/pid by default. No account, cloud service, telemetry or agent API key is involved.

## What the adapters can see

|Adapter and official interface|Installation and limits|
|---|---|
|[Codex CLI hooks](https://developers.openai.com/codex/hooks/)|User hooks.json under CODEX_HOME or ~/.codex. Session, prompt submission, tool start/return, permission request, child start/stop, interrupt and turn stop. Subagents use agent_id with their parent session. The Windows command targets PowerShell. Older clients or nonstandard shells may need different quoting.|
|[Claude Code hooks](https://code.claude.com/docs/en/hooks)|settings.json under CLAUDE_CONFIG_DIR or ~/.claude. Uses the direct argument form. Similar events plus tool failures, StopFailure and session end. Requires a version supporting hook args.|
|[OpenCode plugins](https://opencode.ai/docs/plugins/) and [V2 Promise API](https://github.com/anomalyco/opencode/blob/dev/packages/plugin/src/README.md)|Global plugins/pid.js under XDG_CONFIG_HOME/opencode or ~/.config/opencode. V2 observes prompts, primary model requests, tools and experimental.idle with child IDs when provided. The [V1 object interface](https://opencode.ai/docs/build/plugins/server#support-v1) documented for 1.18.29 observes chat, tools, permission events, child creation, error and idle. Older V1 clients that require a function export are unsupported. Idle never means success. No separate Node install.|
|[Cursor hooks](https://cursor.com/docs/agent/hooks)|~/.cursor/hooks.json version 1. Session start/end, post-tool, stop and identifiable child stops only. Uses desktop PowerShell invocation. Avoids potentially blocking permission and pre-tool hooks. Some client versions omit child IDs and some events. Missing child IDs are skipped.|

Windows CI runs Codex CLI, Claude Code and OpenCode with local test model responses. A separate fixture checks eight simultaneous sessions. Desktop interfaces, managed environments and physical USB are outside these tests. Confirm actual client versions and hook trust on the recipient's system. WSL has a separate home directory, hook shell and network namespace. There is no automatic WSL installation, host-network bridge or firewall exception. Use the generic interface from a Windows-side adapter if needed.

Each command hook accepts at most 1 MiB of JSON, extracts allowlisted fields in memory, sends one best-effort loopback datagram and returns an empty JSON object. There is no call back to a provider. Malformed input or an offline companion supplies no approval decision. Prompts, commands, arguments, transcripts, tool output and arbitrary status text are excluded. A shell tool is called Shell even when it runs tests. Tests are shown only when explicitly categorized. A tool failure alone never increments failed tasks.

Only an explicit tray confirmation or `pid.exe install codex|claude|opencode|cursor` modifies a provider. Use `remove` with the same name to undo it. File changes use a sibling temporary file and a .pid-receipt with the original contents and installed entry. **Treat the receipt as sensitive as the original config.** Unchanged installs restore byte-for-byte. Later edits cause a selective removal and JSON reformat. Unrecognized receipts, unsupported layouts, symlinks, JSON with comments or duplicate keys and modified OpenCode plugins are left for manual review. Provider configuration files are limited to 2 MiB. Avoid editing the pid command itself. Removing the integration preserves other commands added to the same group. Edit provider settings only while the installer is idle.

## Custom agents

Pass one event on standard input to `pid.exe emit` or send its UTF-8 JSON directly over UDP to 127.0.0.1 port 47431. Maximum 1536 bytes. Local applications can forge display data. No network listener binds to external interfaces. The interface cannot run commands.

```json
{"provider":"Custom","session":"t42","parent":"t1","project":"pine","operation":"Tests","state":"testing","seq":3,"event_id":"t42-3","inferred":false,"tokens":820}
```

- Required fields are provider, session, state and operation. Session and parent are provider-scoped opaque strings, each at most 192 bytes. The screen uses a deterministic nickname and the wire uses a non-secret 64-bit hash. Supply a unique child session and set its parent to the parent's session.
- States are working, thinking, reading, testing, waiting, error, done, idle and unknown. Operations are Session, Turn, Files, Editing, Shell, Search, Tool, Permission, Task, Tests, Interrupted, Stale, Review and Model. Unknown fields and categories are rejected. Only send metadata.
- Supply a positive increasing seq and unique event_id for replay protection. Optional time is Unix milliseconds, defaulting to receipt. Inputs over five minutes old or more than three seconds in the future are dropped. Host arrival order is the fallback when provider hooks supply no ordering information. Asynchronous hooks can arrive late or be lost.
- Use a new Turn, Task or Session event to restart an ended conversation. Post-tool and prompt activity can infer thinking. Work goes unknown after two silent minutes or a long host sleep. Waiting expires to unknown after 15 minutes. Done stays 45 seconds, error five minutes, other silent sessions 30 minutes. Loss of contact never fabricates success. The device presents four floors of six. At capacity the companion first replaces completed or unknown sessions, then failed sessions. New active or waiting sessions can also replace idle ones. When all 24 are active or waiting, additional sessions are dropped.
- Elapsed time runs from first observation. Statistics use UTC days. Active time sums working agent-seconds, including inferred work and concurrency, excluding long polling gaps. Completed counts observed turn or child stops, without judging task correctness. Failed counts explicit failed outcomes. Optional tokens is a cumulative per-session count. The total includes only reporting sessions. Unknown totals show dashes. Provider adapters do not guess token usage.
- Aggregate history is saved every 30 seconds and on normal exit. Replay protection remembers up to 16 recent event IDs per session and up to 256 retired sessions. The daily session counter remembers the last 4,096 distinct IDs. These IDs, sequence numbers and token baselines are memory-only. Restarting the companion or exceeding the history window can cause recounting. USB reconnection alone preserves the companion's state.
