# PID1 transport

CDC byte stream. LF terminator, printable ASCII, maximum 240 bytes before LF. Protocol is bidirectional only for handshake and heartbeat. The device has no agent control messages. A USB device can impersonate a monitor. Connect trusted hardware only.

1. The companion probes matching 303A:1001 ports (or a configured port) every three seconds when offline. Send `PID1|HELLO|snapshot,heartbeat`. Only an exact `PID1|DEVICE|pid-43b|24|snapshot,heartbeat` reply enables metadata. HELLO resets sequence and staging.
2. Every two seconds send `PID1|PING`, expect `PID1|PONG`. Close and reprobe on failed I/O. The device clears sessions after eight seconds without a valid HELLO, PING or completed snapshot. It checks for expiry before processing incoming bytes. A late PING cannot reactivate an expired link. Send a fresh HELLO and snapshot.
3. After PONG and before BEGIN the companion sends the optional line `PID1|TIME|45296` for 12:34:56 local time. This is an unsigned integer from 0 to 86399 counting seconds since local midnight. No date, time zone name or location is sent. The display advances this reading with monotonic time and replaces it on each valid sync. A TIME packet is accepted only after HELLO and outside a snapshot. It does not refresh link liveness. Legacy receivers discard the extra line between transactions, and a legacy companion leaves the clock available for manual setup.
4. Send a complete snapshot on change (at most 10 per second) and on heartbeat. At 24 records, bounded snapshots allow recovery without incremental state dependencies.

```
PID1|BEGIN|1|1|4|1|0|327|0|0|1|2|3|4|2|1|4
PID1|A|0123456789abcdef|0000000000000000|Codex|Pip|pine|4|Permission|82|2|0
PID1|END|1
```

BEGIN has increasing sequence, count (0–24), sessions, completed turns, failed turns, active agent-seconds, reported tokens, token availability (0/1), and seven daily session totals, oldest first. Unsigned decimal 32-bit. END repeats sequence.

A has ID and parent (16 lowercase hex each, zero parent for roots), provider, nickname, project alias (12/16/32 characters), state, operation (16 characters), elapsed seconds, seconds since last event and inference flag. Labels use ASCII letters, digits, space, underscore, dot, hyphen and question mark. States 0–8 are working, thinking, reading, testing, waiting, error, done, idle and unknown. The receiver checks uniqueness, sizes, field counts, range and sequence before atomically replacing the model. A malformed frame cancels the pending batch. There is no authentication or checksum above USB, and no commands, prompts or code on this link.

For the local event input see [Integrations](../docs/integrations.md).
