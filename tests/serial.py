"""Use a PTY as a silent, then responding, then interrupted USB monitor."""
import json, os, pathlib, pty, select, socket, subprocess, tempfile, time
master, slave = pty.openpty()
with tempfile.TemporaryDirectory() as root:
    pathlib.Path(root, "settings.json").write_text(json.dumps({"port": os.ttyname(slave)}))
    proc = subprocess.Popen(["companion/target/release/pid","serve"],env=dict(os.environ, PID_HOME=root))
    pending = b""
    def read_line(timeout=6):
        global pending
        end = time.monotonic()+timeout
        while b"\n" not in pending:
            assert select.select([master],[],[],max(0,end-time.monotonic()))[0], "no serial reply"
            pending += os.read(master,4096)
        line,pending=pending.split(b"\n",1)
        return line
    hello = b"PID1|HELLO|snapshot,heartbeat"
    identity = b"PID1|DEVICE|pid-43b|24|snapshot,heartbeat\n"
    try:
        assert read_line()==hello
        os.write(master,identity.replace(b"43b",b"43c"))
        assert read_line()==hello, "metadata leaked before identification"
        for n in range(2):
            if n == 0:
                # A real cold-start probe saw ROM output before the panel
                # finished starting. Do not close and reopen during that gap.
                os.write(master,b"rst:0x15 (USB_UART_CHIP_RESET)\r\n")
                time.sleep(0.9)
            os.write(master,identity)
            assert read_line()==b"PID1|PING"
            os.write(master,b"PID1|PONG\n")
            msg = read_line().split(b"|")
            assert msg[:2]==[b"PID1",b"TIME"] and len(msg)==3
            seconds = int(msg[2])
            local = time.localtime()
            expected = local.tm_hour*3600+local.tm_min*60+local.tm_sec
            assert 0<=seconds<86400 and (seconds-expected+2)%86400<=4
            assert read_line().startswith(b"PID1|BEGIN|1|0|")
            assert read_line()==b"PID1|END|1"
            if not n:
                assert read_line()==b"PID1|PING"
                assert read_line()==hello, "missed heartbeat must trigger a new handshake"
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as client:
            for i in range(24):
                payload = dict(provider="Custom", session=str(i), project="x"*32,
                               state="waiting", operation="Permission", seq=1)
                client.sendto(json.dumps(payload).encode(),("127.0.0.1",47431))
        for _ in range(8):
            line=read_line()
            if line==b"PID1|PING":
                os.write(master,b"PID1|PONG\n")
                assert read_line().startswith(b"PID1|TIME|")
                line=read_line()
            fields=line.split(b"|")
            assert fields[:2]==[b"PID1",b"BEGIN"]
            count=int(fields[3])
            rows=[read_line() for _ in range(count)]
            assert read_line()==b"PID1|END|"+fields[2]
            assert all(b"|4|Permission|" in row and len(row)<=240 for row in rows)
            if count==24:
                assert len({row.split(b"|")[2] for row in rows})==24
                break
        else:
            raise AssertionError("24 simultaneous sessions did not reach the serial port")
        print("Serial identification, local time, heartbeat recovery and 24 sessions passed")
    finally:
        proc.terminate()
        proc.wait()
        os.close(master)
        os.close(slave)
