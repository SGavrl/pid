"""Test the actual Codex CLI and pid using isolated homes and a loopback model.

Run with pid closed. All generated hook and trust settings belong to a disposable
test account. No shell commands are requested from the model.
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


class LocalModel(http.server.BaseHTTPRequestHandler):
    def do_POST(self):
        self.rfile.read(int(self.headers.get("Content-Length", 0)))
        message = dict(id="msg_1", type="message", role="assistant",
                       content=[dict(type="output_text", text="ok")])
        events = [
            dict(type="response.created", response=dict(id="resp_1", status="in_progress")),
            dict(type="response.output_item.done", output_index=0, item=message),
            dict(type="response.completed", response=dict(id="resp_1", status="completed",
                                                          output=[message])),
        ]
        time.sleep(1.5)  # Leave a visible turn before Stop.
        body = "".join(f"event: {e['type']}\ndata: {json.dumps(e)}\n\n" for e in events).encode()
        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):
        pass


def lines(proc):
    result = queue.Queue()

    def reader():
        for line in proc.stdout:
            result.put(line)
        result.put(None)

    threading.Thread(target=reader, daemon=True).start()
    return result


def run(base, local):
    cfg, project, data = base / "cfg", base / "elm", base / "office & test"
    for path in (cfg, project, data, base / "AppData", base / "Local"):
        path.mkdir()
    exe = Path(shutil.copy2(Path(sys.argv[1]).resolve(), data))
    cli = Path(shutil.which(sys.argv[2])).resolve()
    env = {k: os.environ[k] for k in (
        "SystemRoot", "WINDIR", "TEMP", "TMP", "PATH", "COMSPEC", "ProgramFiles",
        "PROGRAMDATA", "PATHEXT", "SYSTEMDRIVE", "USERNAME", "PROCESSOR_ARCHITECTURE",
    ) if k in os.environ}
    env.update(CODEX_HOME=str(cfg), PID_HOME=str(data), HOME=str(base), USERPROFILE=str(base),
               APPDATA=str(base / "AppData"), LOCALAPPDATA=str(base / "Local"),
               NO_PROXY="127.0.0.1", GIT_ALLOW_PROTOCOL="file",
               HTTPS_PROXY="http://127.0.0.1:1", HTTP_PROXY="http://127.0.0.1:1")
    if os.name != "nt":
        env["SHELL"] = "/bin/sh"
    (cfg / "config.toml").write_text(f'''model_provider = "fixture"
model = "gpt-5"
check_for_update_on_startup = false
[features]
plugins = false
[analytics]
enabled = false
[model_providers.fixture]
name = "Fixture"
base_url = "http://127.0.0.1:{local.server_port}/v1"
wire_api = "responses"
request_max_retries = 0
stream_max_retries = 0
''', encoding="utf-8")
    subprocess.run([exe, "install", "codex"], cwd=project, env=env, check=True, timeout=8)

    def check_report(expected):
        before = [(cfg / name).read_bytes() for name in ("hooks.json", "config.toml")]
        report = subprocess.check_output([exe, "check-codex", cli], cwd=project, env=env,
                                         text=True, encoding="utf-8", timeout=20)
        assert expected in report, report
        assert str(base) not in report
        assert before == [(cfg / name).read_bytes() for name in ("hooks.json", "config.toml")]
        print(report.strip().splitlines()[2])

    check_report("Ready  0     Review  9")
    worker = subprocess.Popen([exe, "--stdout"], cwd=project, env=env,
                              stdout=subprocess.PIPE, text=True, encoding="utf-8")
    output = lines(worker)
    server = None
    try:
        assert "HELLO" in (output.get(timeout=8) or ""), "Close pid before testing"
        server = subprocess.Popen([cli, "app-server"], stdin=subprocess.PIPE, stdout=subprocess.PIPE,
                                  env=env, cwd=project, text=True, encoding="utf-8")
        rpc = lines(server)

        def call(method, **params):
            server.stdin.write(json.dumps(dict(id=1, method=method, params=params)) + "\n")
            server.stdin.flush()
            while True:
                raw = rpc.get(timeout=25)
                assert raw, "Codex exited during " + method
                reply = json.loads(raw)
                if reply.get("id") == 1:
                    assert "error" not in reply, reply
                    return reply["result"]
                if reply.get("method") == "error":
                    raise AssertionError(reply)

        info = call("initialize", clientInfo=dict(name="test_pid", version="0.1.0"),
                    capabilities=dict(experimentalApi=True))
        print(info["userAgent"])
        assert Path(info["codexHome"]).samefile(cfg)
        server.stdin.write('{"method":"initialized"}\n')
        server.stdin.flush()
        inventory = call("hooks/list", cwds=[str(project)])["data"][0]
        hooks = inventory["hooks"]
        assert len(hooks) == 9, inventory
        expected = ("& '" + str(exe).replace("'", "''") + "' hook codex | Out-Null"
                    if os.name == "nt" else f"'{exe}' hook codex")
        # Review just the exact fixture commands from the throwaway user file.
        if not all(h["command"] == expected and h["trustStatus"] == "untrusted"
                   and h["statusMessage"] == "pid - update desk display"
                   and h["enabled"] and Path(h["sourcePath"]).samefile(cfg / "hooks.json")
                   for h in hooks):
            raise AssertionError("Unexpected hook inventory in disposable profile")
        decisions = {h["key"]: dict(trusted_hash=h["currentHash"]) for h in hooks}
        call("config/batchWrite", edits=[dict(keyPath="hooks.state", value=decisions,
                                               mergeStrategy="upsert")], reloadUserConfig=True)
        ready = call("hooks/list", cwds=[str(project)])["data"][0]["hooks"]
        assert len(ready) == 9 and all(h["trustStatus"] == "trusted" for h in ready)
        check_report("Ready  9     Review  0")
        print("Codex loaded all nine pid hooks and recorded test profile trust")
        thread = call("thread/start", cwd=str(project), sandbox="read-only",
                      modelProvider="fixture", ephemeral=True)["thread"]["id"]
        call("turn/start", threadId=thread, input=[dict(type="text", text="fixture")])
        deadline = time.monotonic() + 15
        states = []
        while time.monotonic() < deadline:
            line = output.get(timeout=5)
            assert line and "fixture" not in line
            if "|A|" in line:
                row = line.strip().split("|")
                assert row[4] == "Codex" and row[6] == "elm", row
                states.append(row[7])
                print("Received", row[7:9])
                if states[-1] == "6":
                    break
        if "1" not in states or "6" not in states:
            while not rpc.empty():
                raw = rpc.get() or ""
                if "hook" in raw.lower() or "error" in raw.lower():
                    print(raw[:600])
            raise AssertionError(f"Missing Codex prompt or stop event: {states}")
        assert "7" not in states[states.index("1"):], "SessionStart overwrote a live turn"
        print("Codex CLI -> pid -> display protocol passed")
    finally:
        for proc in (server, worker):
            if proc is not None:
                proc.terminate()
                proc.wait(timeout=10)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as root, http.server.ThreadingHTTPServer(
        ("127.0.0.1", 0), LocalModel
    ) as local:
        threading.Thread(target=local.serve_forever, daemon=True).start()
        try:
            run(Path(root).resolve(), local)
        finally:
            local.shutdown()
