# Development log

1. Downloaded and checked the 4.3B-BOX schematic, SDK example, LVGL version, GT911 driver and USB route. See [board record](board.md). Hardware absent.
2. NixOS flake lock resolved, SDL 2.32.60, LVGL 8.4.0 and Rust 1.91.1. Built the shared raster and simulator, checked terminal PNG and passed touch, navigation, paging, sleep and completion tests.
3. Drew the office, six character palettes and frame sequences. Inspected entrance, populated, empty and terminal scenes. Moved the moon off the mullion and adjusted lamp silhouettes. Headless Linux 720,000 frames at 40 ms steps (8 simulated hours), 128.4 µs average CPU-side wall time per frame, 3.05% pixels flushed, RSS 12,180 → 12,180 KiB. No ESP performance inferred.
4. Handshake, transactional snapshots, timeout and loopback event intake. Rendered a real Rust-produced Custom snapshot through the C++ parser. MinGW toolchain needs the matching official Rust compiler and static winpthreads.
5. Checked provider docs and implemented opt-in hooks and the V2 plugin. Tested config merge, undo, changed files, path quoting, error handling, redaction and child identity using temporary fixtures only. The Linux bridge test launched three handler processes in 2.46, 4.08 and 2.48 ms, then rendered their output in LVGL. No real hooks were installed.
6. Built ESP-IDF 5.4.2 for esp32s3. Resolved a cross-target integer-format mismatch and isolated the SDK archive from the parent Git version. Bootloader 13,600 bytes, table 3,072, app 408,096. Verified app checksum, validation hash and offline merge of the flat flash argument file. No physical flash.
7. Nix package and shell builds passed. CTest, ASan/UBSan, 7 Rust tests, 17 reference PNGs, SDL input via Xvfb, pseudo-terminal model rejection, heartbeat failure and recovery passed. After skipping unchanged poses, 720,000 40-ms steps ran at 67.3 µs per scheduled tick, 3.10% pixels flushed, RSS 12,196 → 12,196 KiB. Headless Linux wall times include skipped paints, exclude panel scanout and SDL presentation. No growth observed at the endpoints.
   Cross-built x64 GUI PE. Wine 10.20 under Xvfb launched the tray, wrote diagnostics and exited a second instance. A 30-second idle sample of the Wine pid.exe process (excluding Wine services) measured RSS 19,656 → 19,656 KiB and CPU 0.067% of one core. This is Linux RSS under emulation. Native Windows working set and CPU remain unmeasured.
   Verified the packaged Nix simulator matches the six-agent golden image. Sent Codex, Claude and Cursor fixtures through the packaged PE from a Wine path containing spaces and Unicode. Checked that commands and prompts stayed out of datagrams. The OpenCode plugin passed a mocked V2 API test. A four-day accelerated engine workload processed 86,400 sessions and checked replay and session bounds on each transition. Both zip archives were read back and their internal hashes checked.
8. Pending [acceptance](hardware.md) on a delivered SKU 28141, real Windows 10/11 and supported agent clients. Hosted CI, installation scripts and real provider lifecycle behavior need target-system verification.

## Scene picker and mascot update

- Added a four-scene picker, vertical swipes, keyboard shortcuts, two mascot layouts and NVS preference migration. The simulator remembers the scene independently of demo data. Reviewed the 800 × 480 renders, the six enlarged mascots and the animations. Fixed a timing discrepancy between direct screenshot seeks and live completion playback.
- The Linux suite covers 27 reference images, native SDL navigation and restart, paging, identity, privacy and motion controls. The ESP32-S3 application is 444,752 bytes. The image checksum and validation hash passed. Panel behavior and NVS persistence on hardware remain open.
- On Linux, ran 180,000 headless 40 ms steps per new scene with six demo agents. Each run simulated two hours. Average times include skipped paints and exclude window presentation. Start and end RSS matched in each run.

| Scene | µs per step | Pixels flushed | RSS at both endpoints |
| --- | ---: | ---: | ---: |
| Cloud Garden | 212.0 | 16.24% | 12,412 KiB |
| Orbit | 79.6 | 9.24% | 12,284 KiB |
| Pine Lodge | 100.1 | 9.52% | 12,284 KiB |

## Clock screen saver

- Added a clean clock, two animated landscapes, manual and automatic activation, 12/24-hour formatting, clock startup, USB time sync, standalone setup and preference migration. Manual time is volatile. Alerts and diagnostics stay hidden until the user exits the clock.
- Tested midnight rollover, invalid times, touch navigation, incoming activity while hidden, manual setup, persistence, matching clock pixels with and without sessions, and Linux serial time on a pseudo-terminal. The Windows x64 executable emitted a matching local time under Wine. Native Windows clock behavior and the physical touchscreen remain unverified.
- Inspected the clock and settings captures in the 32-image suite. Each clock face ran for two simulated hours at 40 ms steps with six sessions underneath. Headless mean times and flushed pixel fractions were 0.1 µs and 0.01% for Plain, 32.3 µs and 1.53% for Moon Lake, and 30.5 µs and 2.17% for Sunrise. RSS matched at both endpoints on all three runs.
- Built a 467,504-byte ESP32-S3 application and verified its image checksum and hash. Cold starts, NVS, real USB time sync and drift still need board testing.

## Software audit · 16 December 2026

- Fixed issues with provider configuration preservation, uninstall, history, replay, session capacity, elapsed time, character movement, selection, reconnects, capture and input. See the [audit report](audit.md) for reproductions, coverage and limitations.
- Ran `build/pid-sim --demo overflow --scene office --bench 720000` for eight simulated hours. The final run measured 64.5 µs per headless step with 2.89% of pixels flushed. Resident memory at both endpoints was 12,328 KiB. An earlier run measured 63.5 µs and 12,420 KiB at both endpoints. An intermediate shell exited with signal 15 after writing its results, so the benchmark was repeated to verify a clean exit. These figures include skipped paints and exclude SDL presentation and panel scanout.
- Cross-built the Windows GUI and exercised installation and removal under Wine. Across a 30-second idle sample, process RSS was 19,876 KiB at both endpoints and CPU was 0.10% of one logical core. Wine services are excluded. Native Windows measurements remain pending.
- Rebuilt the 468,608-byte ESP32-S3 application, checked the image hash and verified all three offline flash offsets. Physical display, touch, USB, storage, real provider hooks and native Windows tests remain open.

## First board connection · 17 December 2026

- The factory self-test and widget demo appeared on power-up according to the owner. NixOS detected native USB Serial/JTAG (303A:1001). The chip reported ESP32-S3 revision 0.2, 8 MiB embedded PSRAM, 16 MiB flash, Secure Boot off and flash encryption off.
- Restarted the slow initial read with the bundled esptool 4.14.0 v2 stub and 921600 baud. Read 16,777,216 bytes in 179.6 seconds. Verified the transfer digest, compared the backup with a separate full-chip checksum and rechecked the private file on disk. The factory partition table parsed successfully. No flash writes during backup.

## First pid installation · 17 December 2026

- Wrote the bootloader, application and partition table to the selected ESP32-S3 via USB Serial/JTAG. esptool verified all three hashes and reset the board. The firmware returned its pid-43b identity and answered four direct heartbeat requests. The host sent local clock updates. No live provider hooks were installed.
- On this NixOS system, clearing DTR on open caused repeated restarts. A cold handshake took 879 ms and the old companion closed the port after 400 ms. Preserving DTR and allowing up to 1.6 seconds for identity resolved the issue. The steady-state heartbeat timeout remains 400 ms. Added a delayed ROM-output case to the serial test.
- The rebuilt Linux companion discovered the attached board without a port override in two consecutive runs. Each reported a connection within 0.4 seconds. The first held the port continuously through the 10-second diagnostics update. Rebuilt the Windows executable from the same source. Native Windows testing remains open.

## Provider and Windows readiness · 17 December 2026

- The owner confirmed that Gift demo works on the flashed board. This exercises the local display and input path. Live provider delivery is a separate test.
- Added accepted-event counters in the companion tray and local diagnostics. The OpenCode plugin now includes the V1 object interface alongside V2, with no external JS dependencies. Tests loaded the shipped plugin code with fixture callbacks and captured metadata on an isolated loopback socket.
- Ran the x64 Windows executable under Wine with an isolated network and a mock display. Eight simultaneous sessions, three parent links, permission, completion, explicit failure, duplicate suppression and redaction passed. Accepted 5 Codex CLI, 4 Claude Code and 13 OpenCode fixture events. Windows CI now includes this test. No provider files were edited on a live profile.
- In a separate test, the packaged Windows executable under Wine connected to the physical board through an explicitly mapped COM port. Two diagnostics reports ten seconds apart confirmed the connection with zero sessions. Restored the Linux companion and confirmed the board reconnected. Native Windows auto-discovery and end-to-end events from installed clients still need a Windows machine with those clients and opt-in hooks.

## Windows checkout and idle clock · 17 December 2026

- The [first GitHub run](https://github.com/SGavrl/pid/actions/runs/50066278880) passed on Linux, Windows Server 2022 and the ESP-IDF build runner. On Windows the checkout installed and launched. Both the included x64 executable and the native build handled eight simulated sessions across three providers. The native build averaged 8.74 MiB working set and reported 0.000% of one logical core at the runner's sampling precision over 30 seconds without a display. Physical Windows 10/11 testing with real providers remains open.
- Removed automatic backlight shutoff. The clock appears after five idle minutes by default. Active work, permission requests or errors on any floor keep the display on its current view and dismiss an automatic clock. A manually selected clock remains private. The previous settings layout is preserved.
- Verified the idle boundary, busy and manual modes, wake during a touch and legacy preferences in the shared code. Reviewed the changed settings screenshots and a 30-minute simulated busy office. Updated only the 468,512-byte application on the board at offset `0x10000`, verified its flash hash and confirmed the Linux companion reconnected.

## Windows Codex delivery

Reproduced zero events on Windows Server 2022 with Codex CLI 0.178.0, nine trusted hooks and a completed local fixture turn. The earlier test invoked cmd.exe. Native Codex used PowerShell. Switching to PowerShell invocation and waiting for the GUI process delivered the prompt and stop events. Added the native CLI test to CI, including read-only hook status checks. The Windows fixture exercises both PowerShell generations. An out-of-order SessionStart can no longer hide a running turn. The upgrade requires consent and preserves the pre-install configuration for removal. Live Windows 10/11 with an attached display still needs user confirmation.

## Local agent client tests

Verified native Claude Code 2.1.351 and OpenCode 2.6.1 on Windows Server 2022 and Linux using fresh temporary profiles, the generated hooks or plugin, and a loopback model endpoint. The Windows executable emitted Claude turn and completion frames and OpenCode model activity and idle frames. A separate Windows test runs eight concurrent sessions with structured events. The desktop user interfaces and a live account with the USB display remain manual checks.
