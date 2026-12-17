"""Launch Claude Code and OpenCode with local-only fixture responses.

Requires both CLIs and the companion as arguments. All agent, plugin, hook
and history files are scoped to a disposable test profile.
"""
import http.server
import json
import os
from pathlib import Path
import queue
import shutil
import subprocess
import sys
import tempfile
import threading
import time

from codex_cli import lines


class LocalMessages(http.server.BaseHTTPRequestHandler):
    calls = 0

    def do_POST(self):
        data = json.loads(self.rfile.read(int(self.headers["Content-Length"])))
        if "count_tokens" in self.path:
            return self.reply({"input_tokens": 4})
        if "messages" not in self.path:
            self.send_error(404)
            return
        LocalMessages.calls += 1
        msg = dict(id="msg_local", type="message", role="assistant", model=data["model"],
                   content=[], stop_reason=None, stop_sequence=None,
                   usage=dict(input_tokens=4, output_tokens=0))
        pieces = [
            dict(type="message_start", message=msg),
            dict(type="content_block_start", index=0, content_block=dict(type="text", text="")),
            dict(type="content_block_delta", index=0, delta=dict(type="text_delta", text="done")),
            dict(type="content_block_stop", index=0),
            dict(type="message_delta", delta=dict(stop_reason="end_turn", stop_sequence=None),
                 usage=dict(output_tokens=1)),
            dict(type="message_stop"),
        ]
        time.sleep(1.1)
        if not data.get("stream"):
            return self.reply(dict(msg, content=[dict(type="text", text="done")],
                                   stop_reason="end_turn"))
        body = "".join(f"event: {e['type']}\ndata: {json.dumps(e)}\n\n" for e in pieces).encode()
        self.reply(body, "text/event-stream")

    def reply(self, obj, content_type="application/json"):
        body = obj if isinstance(obj, bytes) else json.dumps(obj).encode()
        self.send_response(200)
        self.send_header("Content-Type", content_type)
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def run(base, local):
    exe = Path(sys.argv[1]).resolve()
    cc, oc = [str(Path(p).resolve()) for p in sys.argv[2:]]
    project = base / "elm"
    cfg = base / ".config"
    data = base / "test & café"
    for path in (project, cfg / "opencode", data, base / "AppData", base / "Local"):
        path.mkdir(parents=True)
    exe = Path(shutil.copy2(exe, data))
    url = f"http://127.0.0.1:{local.server_port}"
    env = {k: os.environ[k] for k in (
        "SystemRoot", "WINDIR", "TEMP", "TMP", "PATH", "COMSPEC", "ProgramFiles",
        "PROGRAMDATA", "PATHEXT", "SYSTEMDRIVE", "USERNAME", "PROCESSOR_ARCHITECTURE",
        "SHELL",
    ) if k in os.environ}
    env.update(PID_HOME=str(data), HOME=str(base), USERPROFILE=str(base),
               APPDATA=str(base / "AppData"), LOCALAPPDATA=str(base / "Local"),
               XDG_CONFIG_HOME=str(cfg), CLAUDE_CONFIG_DIR=str(base / ".claude"),
               NO_PROXY="127.0.0.1,localhost", GIT_ALLOW_PROTOCOL="file",
               HTTPS_PROXY="http://127.0.0.1:1", HTTP_PROXY="http://127.0.0.1:1",
               ANTHROPIC_BASE_URL=url, ANTHROPIC_API_KEY="fixture-only",
               CLAUDE_CODE_DISABLE_NONESSENTIAL_TRAFFIC="1", DISABLE_AUTOUPDATER="1",
               OPENCODE_DISABLE_AUTOUPDATE="true", OPENCODE_DISABLE_MODELS_FETCH="true")
    settings = {"providers": {"anthropic": {"settings": {"baseURL": url + "/v1"}}}}
    (cfg / "opencode/opencode.json").write_text(json.dumps(settings))
    for name in ("claude", "opencode"):
        subprocess.run([exe, "install", name], check=True, env=env, cwd=project, timeout=5)
    worker = subprocess.Popen([exe, "--stdout"], cwd=project, env=env,
                              stdout=subprocess.PIPE, text=True, encoding="utf-8")
    output = lines(worker)
    try:
        assert "HELLO" in (output.get(timeout=8) or ""), "Close pid before testing"
        for provider, cmd in [
            ("Claude", [cc, "-p", "--no-session-persistence", "--model", "sonnet", "fixture"]),
            ("OpenCode", [oc, "run", "--standalone", "--model",
                          "anthropic/claude-sonnet-4-6", "fixture"]),
        ]:
            before = LocalMessages.calls
            result = subprocess.run(cmd, cwd=project, env=env, timeout=42,
                                    capture_output=True, stdin=subprocess.DEVNULL)
            states = []
            deadline = time.monotonic() + 3
            while time.monotonic() < deadline:
                try:
                    line = output.get(timeout=1)
                except queue.Empty:
                    continue
                assert line and "fixture" not in line
                if "|A|" in line:
                    row = line.strip().split("|")
                    if row[4] == provider:
                        states.append((row[6], row[7], row[8]))
            print(provider, "requests", LocalMessages.calls-before, "states", states, flush=True)
            assert result.returncode == 0 and b"done" in result.stdout, (
                result.returncode, result.stdout[-350:], result.stderr[-600:])
            assert LocalMessages.calls > before
            active, final = ("1", "6") if provider == "Claude" else ("0", "7")
            assert any(project == "elm" and state == active
                       for project, state, operation in states), states
            assert states[-1][:2] == ("elm", final), states
            print(provider, "native CLI -> pid -> display protocol passed", flush=True)
    finally:
        worker.terminate()
        worker.wait(timeout=10)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as root, http.server.ThreadingHTTPServer(
        ("127.0.0.1", 0), LocalMessages
    ) as local:
        threading.Thread(target=local.serve_forever, daemon=True).start()
        try:
            run(Path(root).resolve(), local)
        finally:
            local.shutdown()
