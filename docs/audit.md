# pid 0.1.0 software audit · 16 December 2026

Reviewed the shared display, UI state, all four scenes and three clock faces, simulator, USB protocol, ESP32-S3 board code, Rust companion, provider adapters, installer and release tooling. Provider checks used temporary profiles and structured fixtures. No hooks were installed in a live agent profile.

## Findings addressed

| Priority | Failure or risk | Change and regression coverage |
| --- | --- | --- |
| High | Removing a hook could delete an unrelated file with the same receipt name. Duplicate keys in JSON could silently discard settings. Adding a command to an installed group could leave pid behind on removal. | Validate receipts before use, reject ambiguous JSON, check concurrent changes, and remove only owned entries. Tests in `companion/src/hooks.rs` include malformed receipts, identical pre-existing entries, siblings, escaped keys and Windows paths. |
| High | Uninstall could change provider settings while the active tray still held the executable. A failed history read could lead to data loss. | Acquire the instance lock before removal. Stop on missing installation paths. Compare stored history bytes before replacing them and expose save failures in Diagnostics. See `tests/bridge.py` and the history test in `companion/src/main.rs`. |
| High | A replay after retirement could revive a finished session. Idle sessions could block later work. OpenCode child metadata could erase an observed working state. | Retain the bounded replay window across retirement, give live work priority over idle sessions and update relationships independently. Clip active time to midnight and the stale threshold. Check each bound during 86,400 simulated sessions in `companion/src/model.rs`. |
| High | A late PING could revive a timed-out USB link. At 25 Hz the old read limit allowed 25,600 bytes/s, below 35,830 bytes/s for ten of the tested full snapshots per second. | Expire before parsing, require a new handshake and drain up to five 1 KiB chunks per UI iteration. `tests/serial.py` and `tests/edge_cases.py` exercise loss, recovery and bursts. The throughput comparison is a budget calculation. Physical throughput remains open. |
| Medium | Replacing the same desk 119 times produced a 178.6-second wait after the aisle was free. Reordering could also change a character or send details to the wrong floor. | Rebuild pending walks, reserve existing looks first, follow the selected ID and return to the originating view. The same case now has zero extra delay. `tests/tests.cpp` also checks 2,000 reordered updates for collisions. |
| Medium | Full touch queues could lose a release. A second finger could become a tap. Startup settings were shared across tasks. | Preserve touch edges, coalesce moves, cancel multi-touch, copy startup preferences before starting tasks and retry failed NVS commits. The ESP-IDF build checks compilation. Exercise timing and I²C behavior on the board. |
| Medium | Invalid CLI times could abort. A slow or split pipe could produce a disconnected screenshot. The SDL test reused a developer's capture path. | Validate numeric ranges, bound headless reads and wait for a delayed producer, respect link expiry, and isolate SDL captures. See `tests/edge_cases.py` and `tests/sdl.sh`. |
| Medium | Malformed or oversized event input could be partially accepted. An unrecognized stop status could imply a successful task. | Reject invalid events and overlength input, map unknown outcomes conservatively and keep privacy enabled on unreadable settings. Test the hook process, UDP bridge and serial output in isolated profiles. |

## Verification

- `nix develop -c make test` runs two CTest targets, 16 Rust tests, 32 reference PNG comparisons, CLI and privacy checks, a UDP bridge, a pseudo-terminal, SDL input on Xvfb and ASan/UBSan on the shared UI and protocol. The test suite uses port 47431.
- `tests/render.cpp` compared flushed RGB565 pixels with 384 full renders. The plain clock produced no new flush during 59 incoming state changes within one minute, then refreshed at the minute boundary. A separate comparison checks identical clock images with and without 24 waiting sessions.
- `node tests/opencode.mjs` exercises the mocked plugin API. The [provider guide](integrations.md) links the reviewed hook interfaces and lists their limitations. Rust Clippy passed with warnings treated as errors on Linux.
- The ESP32-S3 application is 468,608 bytes. The image checksum and validation hash passed. An offline merge matched the bootloader at `0x0`, partition table at `0x8000` and app at `0x10000` byte for byte.
- The Windows x64 GUI binary launched under Wine in an isolated prefix. Tested installation from a path containing spaces, Start menu creation, diagnostics, duplicate launch, refusal to unconfigure while active and removal after stopping the process. This test used a forced stop. Normal tray shutdown is still a native Windows check.
- See the [development log](log.md) for simulator and Wine measurements.
- The Nix flake passed both CTest targets and its Moon Lake screenshot matched the reference byte for byte. The release checks verified both archives and their internal checksums. A separate comparison checked the packaged executables, firmware, scripts and tracked source files against the workspace.

## Remaining uncertainty

The [acceptance checklist](hardware.md) covers the physical SKU 28141, sustained USB and touch load, NVS, power and panel behavior, Windows 10/11, real agent clients and native performance. Hosted CI was not run here. Local UDP messages can be forged by other applications on the computer. Only trusted USB devices should be attached. Events without ordering information can arrive late or be lost, and replay protection has finite capacity. No display interaction grants permissions.
