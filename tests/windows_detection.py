"""Run the Windows executable through a private profile and the stdout transport.
Requires Python and Node on the development runner only. Profiles are disposable.
"""
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
from queue import Queue
import shutil
import socket
import subprocess
import sys
import tempfile
import threading
import time

windows = os.name == "nt"
prefix = [] if windows else ["wine"]
root = None if windows else Path(os.environ["WINEPREFIX"]) / "drive_c"
source = Path(sys.argv[1]).resolve()


def winpath(file):
    return str(file) if windows else "C:\\" + str(file.relative_to(root)).replace("/", "\\")


def hook(provider, name, session, project, **extras):
    event = dict(hook_event_name=name, session_id=session,
                 cwd="C:\\private\\" + project, prompt="private",
                 tool_input={"command":"private"}, **extras)
    args = prefix + [str(exe), "hook", provider]
    if provider == "codex":
        if windows:
            # Test the actual generated command with both generations of PowerShell.
            shell = "powershell.exe" if session == "secret-a" else "pwsh.exe"
            args = [shell, "-NoProfile", "-Command", commands[name]]
        else:
            # Wine's Unix launcher escapes raw /C command strings. Use cmd
            # to execute the same quoted path and arguments in a batch file.
            args = ["wine", "cmd.exe", "/C", "codex-probe.cmd"]
    payload = json.dumps(event).encode()
    r = subprocess.run(args, input=payload, capture_output=True, timeout=8,
                       env=env, cwd=folder)
    expected = b"" if windows and provider == "codex" else b"{}"
    assert r.returncode == 0 and r.stdout.strip() == expected, (provider, r)
    assert not r.stderr, r.stderr


def read():
    for line in server.stdout:
        lines.put(line.strip())
    lines.put(None)


def snapshot(size, predicate=lambda rows: True):
    deadline = time.monotonic() + 8
    rows = []
    while time.monotonic() < deadline:
        line = lines.get(timeout=8)
        assert line is not None, "Companion exited"
        assert b"private" not in line and b"secret" not in line
        fields = line.decode().split("|")
        if fields[1] == "BEGIN":
            rows = []
            sequence, count = fields[2], int(fields[3])
        elif fields[1] == "A":
            rows.append(fields)
        elif fields[1] == "END":
            assert sequence == fields[2] and count == len(rows)
            if count == size and predicate(rows):
                return rows
    raise AssertionError(("Expected session count", size, rows))


with tempfile.TemporaryDirectory(dir=root) as temp:
    home = Path(temp).resolve()
    folder = home / "dev's office & café"
    folder.mkdir()
    exe = folder / "pid.exe"
    shutil.copyfile(source, exe)
    (home / "settings.json").write_text("{}", encoding="utf-8")
    env = dict(os.environ, PID_HOME=winpath(home), CODEX_HOME=winpath(home))
    if windows:
        subprocess.run([exe, "install", "codex"], check=True, env=env, timeout=8)
        config = json.loads((home / "hooks.json").read_text(encoding="utf-8"))
        commands = {event: groups[0]["hooks"][0]["command"]
                    for event, groups in config["hooks"].items()}
    else:
        (folder / "codex-probe.cmd").write_text('@echo off\n"%~dp0pid.exe" hook codex\n',encoding="ascii")
    events = json.loads(subprocess.check_output(["node", "tests/opencode.mjs", "--json"],timeout=10))
    lines = Queue()
    server = subprocess.Popen(prefix + [str(exe), "--stdout"], env=env, stdout=subprocess.PIPE)
    threading.Thread(target=read, daemon=True).start()
    try:
        # Never send fixtures unless our own child owns the single-instance port.
        assert lines.get(timeout=12) == b"PID1|HELLO|snapshot,heartbeat", "Close pid before running tests"
        snapshot(0)
        hook("codex","UserPromptSubmit","secret-a","elm",turn_id="turn-a")
        hook("claude","UserPromptSubmit","secret-a","ash")
        snapshot(2)
        with ThreadPoolExecutor(max_workers=4) as pool:
            jobs = [
                pool.submit(hook,"codex","PermissionRequest","secret-a","elm",tool_use_id="p1"),
                pool.submit(hook,"claude","PreToolUse","secret-a","ash",tool_name="Read",tool_use_id="r1"),
                pool.submit(hook,"codex","SubagentStart","secret-a","birch",agent_id="child"),
                pool.submit(hook,"codex","UserPromptSubmit","secret-b","cedar",turn_id="turn-b"),
            ]
            for job in jobs:
                job.result()
        hook("claude","SubagentStart","secret-a","larch",agent_id="child")
        hook("codex","PermissionRequest","secret-a","elm",tool_use_id="p1")
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as udp:
            for event in events:
                assert server.poll() is None
                udp.sendto(json.dumps(event).encode(), ("127.0.0.1", 47431))
        rows = snapshot(8, lambda rs: any(r[6:9] == ["maple", "4", "Permission"] for r in rs))
        def agent(project, state, op):
            return next(r for r in rows if r[6:9] == [project, str(state), op])
        assert agent("birch",0,"Task")[3] == agent("elm",4,"Permission")[2]
        assert agent("ash",2,"Files")[4] == "Claude"
        assert agent("larch",0,"Task")[3] == agent("ash",2,"Files")[2]
        assert agent("cedar",1,"Turn")[4] == "Codex"
        assert agent("pine",0,"Model")[4] == "OpenCode"
        assert agent("maple",8,"Task")[3] == agent("maple",4,"Permission")[2]
        assert len(set(r[2] for r in rows)) == 8
        hook("codex","SubagentStop","secret-a","birch",agent_id="child")
        hook("claude","StopFailure","secret-a","ash")
        rows = snapshot(8, lambda rs: sum(r[7] in ("5","6") for r in rs) == 2)
        assert agent("birch",6,"Task")[4] == "Codex"
        assert agent("ash",5,"Turn")[4] == "Claude"
        print("8 simultaneous sessions, three parent links, permission, completion, failure and privacy passed")
        for _ in range(65):
            detail = (home/"diagnostics.txt").read_text()
            if "Codex CLI = 5\n" in detail and "Claude Code = 4\n" in detail and "OpenCode = 13\n" in detail:
                break
            time.sleep(.2)
        else:
            raise AssertionError(detail)
        assert "private" not in detail and "secret" not in detail and "Cursor = 0" in detail
        print("Accepted events and duplicate suppression passed", detail.split("since pid started")[-1])
    finally:
        if server.poll() is None:
            server.terminate()
        server.wait(timeout=6)
