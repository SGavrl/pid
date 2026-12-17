"""Exercise the actual hook process, UDP receiver, framing and LVGL screen."""
import json, os, pathlib, subprocess, tempfile, time, selectors
exe = "companion/target/release/pid"
with tempfile.TemporaryDirectory() as home:
    env = dict(os.environ, PID_HOME=home, HOME=home, CODEX_HOME=home,
               CLAUDE_CONFIG_DIR=home, XDG_CONFIG_HOME=home)
    proc = subprocess.Popen([exe, "--stdout"], stdout=subprocess.PIPE, env=env, bufsize=0)
    try:
        sel = selectors.DefaultSelector()
        sel.register(proc.stdout, selectors.EVENT_READ)
        def chunk():
            assert sel.select(4), "companion timed out"
            data = os.read(proc.stdout.fileno(), 4096)
            assert data, "port busy or companion stopped"
            return data
        stream = chunk()
        assert stream.startswith(b"PID1|HELLO")
        guard = subprocess.run([exe, "unconfigure"], env=env, timeout=2)
        assert guard.returncode == 1, "uninstall must stop while the companion is live"
        timings = []
        for provider, name in [("claude","UserPromptSubmit"),("claude","SubagentStart"),("codex","PermissionRequest")]:
            payload = dict(session_id="secret-session", hook_event_name=name, prompt="secret data",
                           cwd="C:\\secret\\pine", tool_input={"command":"secret"})
            if name == "SubagentStart":
                payload["agent_id"] = "child"
            start = time.monotonic()
            result = subprocess.run([exe, "hook", provider], input=json.dumps(payload).encode(), env=env,
                                    capture_output=True, check=True, timeout=2)
            timings.append(round((time.monotonic() - start)*1000,2))
            assert json.loads(result.stdout) == {} and not result.stderr
        for _ in range(8):
            stream += chunk()
            if stream.count(b"|pine|") >= 3 and b"|Permission|" in stream and stream.rstrip().splitlines()[-1].startswith(b"PID1|END|"):
                break
        assert b"secret" not in stream and b"|Permission|" in stream
        assert stream.count(b"|pine|") >= 3
        subprocess.run(["build/pid-sim","--at","7400","--screenshot","build/bridge.png"],
                       input=stream, check=True)
        print("Hook process wall ms",timings)
    finally:
        proc.terminate()
        proc.wait()
