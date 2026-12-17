# First flash and acceptance

For the maker. Ship the device preflashed. The recipient needs only the Windows companion.

## Identify the 800 × 480 4.3B-BOX and back up the factory image

Check the product label, panel and [board record](board.md). Close any program using the port. Flashing overwrites the factory application and partition table. Back up the original first. The procedure is for a stock, unsecured SKU 28141. A data cable and adequately powered PC port are required.

```sh
nix develop .#firmware
make firmware
ls -l /dev/serial/by-id/
PORT=/dev/ttyACM0
```

Use the actual port for this board. On NixOS, if the port is restricted to the dialout group, `sudo setfacl -m "u:$(id -un):rw" "$PORT"` gives your account access for the life of that device node. Check the USB identity again after reconnecting. Confirm the display variant on the product label. Several models share Espressif's USB ID.

```bash
(
  set -eC
  umask 077
  backup=original-28141.bin
  # Reserve a new file. Noclobber stops a repeat run overwriting a good backup.
  : > "$backup"
  tool=(.deps/py/bin/python -m esptool --chip esp32s3 --port "$PORT" --baud 921600)
  "${tool[@]}" read_flash 0 0x1000000 "$backup"
  test "$(stat -c %s "$backup")" -eq 16777216
  sha256sum "$backup"
)
```

Keep the backup private. Do not continue after a failed read. If you already have a verified factory image for this unit, keep it in a safe place and skip the backup command.

## Install pid after verifying the backup

The next command replaces the bootloader, partition table and stock application. Leave the cable connected until the write and hash checks finish.

```sh
cd dist/flash
../../.deps/py/bin/python -m esptool --chip esp32s3 --port "$PORT" write_flash @flash_args
```

If auto-reset fails, hold BOOT, press and release RESET, then release BOOT and retry. If the device stays in download mode after flashing, press RESET once. The release's flat `flash_args` also works with esptool 4.14.0 from the flash directory.

| Image or area | Offset | Allocation |
|---|---|---|
| bootloader.bin | 0x0000 | before 0x8000 |
| partition-table.bin | 0x8000 | 4 KiB |
| NVS settings | 0x9000 | 24 KiB, no file |
| pid.bin | 0x10000 | 4 MiB factory application |

Flash is DIO 80 MHz, 16 MiB. Remaining flash is unallocated. Firmware uses octal 80 MHz PSRAM, one scanout buffer and two 10-line RGB bounce buffers. Check for tearing under load. Binary checksums and successful cross compilation do not verify a panel.

## Acceptance checklist

- [ ] Inspect SKU, display size, enclosure markings and USB route. Confirm power margin and cold boot without brownouts.
- [x] Confirm native USB enumeration on NixOS and verify a private 16 MiB backup against the factory flash.
- [x] Program and verify all three flash offsets. Confirm pid boots and responds to the USB handshake and heartbeats.
- [x] Verify automatic Linux discovery, a sustained connection through multiple heartbeats and reconnection after restarting the companion.
- [ ] Confirm PSRAM in use and stable 800 × 480 output. Check color order, sync, orientation, edges, flicker and tearing.
- [ ] Confirm GT911 address and tap all corners. Check swipes, day-long touch responsiveness, brightness, continuous backlight and settings after unplugging.
- [ ] Choose all four scenes. Check the Orbit portrait strip and Cloud Garden island taps, swipe directions, scene persistence across power cycles and migration from a six-byte preference record. Compare legibility and animation with six agents in every scene.
- [ ] Test the clock with no USB data and set time manually. Verify sync from the PC, midnight and DST adjustments, clock-only startup, the five-minute idle clock, return on new work, no timeout during activity, swipe across all faces and single-tap return. Disconnect data while maintaining power, then measure time drift. Recheck preferences after complete power loss.
- [ ] Confirm Windows 10 and 11 enumeration, VID/PID and CDC port. Test identification, no activity until hooks arrive, unplug/replug, reboot, suspend and resume with several Espressif devices attached.
- [ ] Send 24 sessions at 10 snapshots per second. Check for partial updates, lost serial data and missed heartbeats alongside touch input. Stop the host for eight seconds, verify stale sessions disappear, then reconnect. Hold one finger down while adding and releasing a second. Confirm the canceled gesture never opens a view.
- [ ] Tap the logo. Record update rate, frame time, free internal RAM, PSRAM, largest internal block and queue depth. Run six agents and overflow for 24 hours. Check watchdog, heat, retained heap and brightness at a real desk.
- [ ] Check that long names, failed jobs, permission requests and inferred states match the PC. Confirm touches cannot send approval or control traffic. Ensure demo is off after reboot.

## Windows and provider checks

- [x] Run checkout installation, event fixtures, duplicate-instance and idle performance checks in Windows Server 2022 CI.
- [ ] Repeat `tests/windows.ps1 -Exe .\pid.exe` on representative desktops with pid closed. It launches a disposable copy and measures 30 seconds of idle CPU and working set. Targets are under 1% of one core and under 30 MiB.
- [ ] Exercise tray, Explorer restart, launch at login, portable and installed paths with spaces/Unicode, settings reload and removal without elevation.
- [x] Run the Windows executable under Wine against provider fixtures and separately verify a physical USB link through a mapped COM port.
- [ ] On Windows, exit Gift demo. Record the tray counts, run one task each in Codex CLI, Claude Code and OpenCode, and check the correct counter rises and Terminal shows the matching provider. Repeat with concurrent sessions and after restart.
- [ ] With user consent, test real supported provider versions in isolated profiles. Confirm trust, concurrent turns, child identities, allow/deny behavior, interrupts, IDE shutdown, no decision changes, disabled hooks and restoration of a customized config.
- [ ] Review diagnostic files and capture wire traffic for unexpected data. Remove test profiles and inspect gift onboarding in a clean account.
