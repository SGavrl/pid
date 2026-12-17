"""Process-level boundary checks. Use private data and never start an agent."""
import json
import os
from pathlib import Path
import subprocess
import tempfile
import time

SIM = "build/pid-sim"
HOST = "companion/target/release/pid"
HELLO = b"PID1|HELLO|snapshot,heartbeat\n"


def run(*args, data=b"", expect=0):
    p = subprocess.run(args, env=env, input=data, capture_output=True, timeout=8)
    assert p.returncode == expect, (args, p.returncode, p.stderr[:256])
    return p.stdout


def batch(seq, count):
    rows = [f"PID1|BEGIN|{seq}|{count}|24|0|0|0|0|0|0|0|0|0|0|0|24"]
    for i in range(1, count + 1):
        rows.append(f"PID1|A|{i:016x}|0000000000000000|{'A'*12}|{'B'*16}|{'C'*32}|4|{'D'*16}|4294967295|4294967295|0")
    rows.append(f"PID1|END|{seq}")
    assert all(len(row) <= 240 for row in rows)
    return ("\n".join(rows) + "\n").encode()


with tempfile.TemporaryDirectory() as root:
    env = dict(os.environ, PID_HOME=root)
    pic = str(Path(root) / "frame.png")
    for flag, value in [
        ("--at", "xyz"), ("--at", "-1"), ("--at", "9999999999999999999999"),
        ("--at", "345junk"), ("--bench", "-1"), ("--bench", "0"),
        ("--bench", "2147483648"), ("--time", "24:00"), ("--view", "invalid"),
    ]:
        run(SIM, flag, value, "--screenshot", pic, expect=2)
        assert not Path(pic).exists()

    event = dict(provider="Custom", session="private-id", project="C:\\secret\\private",
                 state="working", operation="Editing")
    raw = json.dumps(event).encode()
    for operation in ("emit", "snapshot"):
        run(HOST, operation, data=raw.ljust(1537), expect=2)
        run(HOST, operation, data=json.dumps(dict(event, session="")).encode(), expect=2)
    Path(root, "settings.json").write_text('{"private":true}', encoding="utf-8-sig")
    wire = run(HOST, "snapshot", data=raw)
    assert b"|Private|" in wire and b"secret" not in wire and b"private" not in wire

    def frame(wire, stamp=7000, *args):
        run(SIM, "--screenshot", pic, "--at", str(stamp), *args, data=wire)
        return Path(pic).read_bytes()

    full = batch(1, 24)
    assert 3072 < len(full) < 4096
    first = frame(HELLO + full)
    last = frame(HELLO + batch(2, 1))
    assert first != last
    # Writer starts late, then pauses with a partial line in the pipe.
    with subprocess.Popen([SIM, "--at", "7000", "--screenshot", pic],
                          stdin=subprocess.PIPE, stderr=subprocess.PIPE, env=env) as p:
        time.sleep(0.09)
        p.stdin.write(HELLO + full[:21])
        p.stdin.flush()
        time.sleep(0.05)
        _, err = p.communicate(full[21:], timeout=3)
        assert p.returncode == 0 and b"PID1|DEVICE" in err
        assert Path(pic).read_bytes() == first
    # A second complete snapshot straddling the simulator read boundary.
    assert frame(HELLO + full + batch(2, 24) + batch(3, 1)) == last
    assert frame(HELLO + full + batch(2, 3)[:-8]) == first
    assert frame(HELLO + full + batch(1, 1)) == first
    assert frame(HELLO + full, 8000) == frame(b"", 8000)
    assert frame(HELLO + full, 7000, "--clock", "plain", "--time", "03:00") == frame(
        b"", 7000, "--clock", "plain", "--time", "03:00")
    print(f"CLI validation, privacy, {len(full)}-byte snapshots, truncation and expiry passed")
