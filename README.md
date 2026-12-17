# pid_ · Night Shift

A tiny pixel-art office for **Codex CLI, Claude Code and OpenCode**. Watch an agent settle into a desk, raise a hand for permission or celebrate a finished turn. Switch to a quiet clock whenever you like.

![Six characters in the office, demo mode](tests/golden/six.png)

## Install on Windows 10 or 11 · x64

If your display already runs pid, **double-click `Install.cmd` in the top folder**. The Windows companion is included. Installation works offline with a standard Windows account.

To get the folder, [download the ZIP](https://github.com/SGavrl/pid/archive/refs/heads/main.zip) and **Extract All**, or run these commands in PowerShell with Git installed.

```powershell
git clone https://github.com/SGavrl/pid.git
cd pid
.\Install.cmd
```

1. Plug in the display with a USB-C **data** cable. Exit **Settings → Gift demo** if the office says **DEMO**. Look for **LINK**.
2. Click the green terminal icon by the Windows clock. It may be behind the **^** arrow. Select **Codex CLI**, **Claude Code** or **OpenCode** and confirm each integration you want. Restart those tools, including the OpenCode server. In Codex, type `/hooks` and review the nine **pid - update desk display** entries. Trust only the ones that point to your installed pid.exe.
3. Start a task in one tool. Reopen the tray menu and check its **event count** goes up. Tap **Terminal** on the display to see the provider and project. Repeat with each tool. Choose **Launch at login** if you want automatic startup.

**Already checked Codex CLI but saw no events?** Quit pid from the tray, close Codex and run the latest **Install.cmd**. Accept **Update pid's Codex hooks for PowerShell?** when prompted. Start Codex and review the changed entries in `/hooks`. Choose **Check Codex** in the tray to check trust. **Ready 9** means the hooks are enabled and trusted. Send a new prompt to verify delivery. [Troubleshooting](docs/integrations.md#codex-on-windows)

The app lives in `%LOCALAPPDATA%\pid\bin` and appears as **pid - Night Shift** in Start. You can move or delete the downloaded folder after installation. You don't need a compiler, Python, Node.js or a firmware update to use the companion. Windows may warn about this unsigned build. Check the source of the download before running it.

**Update** by quitting pid from the tray, running `git pull --ff-only` in the cloned folder and opening `Install.cmd` again. **Uninstall** by quitting pid and running `%LOCALAPPDATA%\pid\bin\Uninstall.cmd`. Removal also deletes pid settings and history.

[Gift guide](docs/gift.md) · [Agent setup and troubleshooting](docs/integrations.md) · [New, unflashed display](docs/hardware.md)

## Build and test

The Waveshare ESP32-S3-Touch-LCD-4.3B-BOX (SKU 28141) and the Linux simulator share C++ scenes, fonts, animation, touch controls, LVGL drawing and USB parsing. The device is read-only. It has no way to approve an agent request.

[Board sources](docs/board.md) · [Development results](docs/log.md) · [Bug audit](docs/audit.md)

## Try it on x86_64 NixOS

With flakes enabled, work from the repository root. For an extracted maker archive, open the clean source directory and run `git init` then `git add .` once. That keeps build caches out of flake inputs and provides the release file list. Start the simulator with

```sh
nix run . -- --demo six
```

Click **Scenes** or press **S** to open the illustrated picker. Use **← / →** or swipe up or down on the scene to cycle. Changing scenes keeps the sessions, elapsed time, alerts and current page.

![Four scene choices in the native simulator](tests/golden/scenes.png)

| Scene | What you’ll see | Start directly |
| --- | --- | --- |
| [Night Shift](tests/golden/six.png) | The original office and city skyline | `--scene office` |
| [Pine Lodge](tests/golden/lodge.png) | Snow on the pines, lanterns and a flickering hearth | `--scene lodge` |
| [Cloud Garden](tests/golden/garden.png) | Six little AI mascots on floating islands | `--scene garden` |
| [Orbit](tests/golden/orbit.png) | One mascot up close and a strip of companions | `--scene orbit` |

Try `nix run . -- --demo six --scene garden`. Both mascot scenes are free of humanoid characters. Click a desk or an island for details. In Orbit, select a mascot in the bottom row, then tap its large portrait for details. To rotate which character represents each agent, use the sliders at bottom right and change **Character set**.

The window is 800 × 480. Swipe horizontally for Terminal and Stats. Tap the page count to cycle floors. Click the pid logo or press F2 for diagnostics. F12 writes `build/capture.png` in a development checkout with a build directory. Escape exits.

Without `--demo`, the office starts disconnected. The number keys 0 through 9 explicitly load the demos in this order.

|0|1|2|3|4|5|6|7|8|9|
|---|---|---|---|---|---|---|---|---|---|
|empty|one|three|six|permission|failure|completion|subagent|disconnect|overflow|

Every demo view showing agent data has an amber DEMO tag. Settings → Gift demo starts the six-agent cast or returns to USB. No demo state is saved across boots. The simulator stores interactive scene changes, clock settings and the start screen in the SDL preference directory (usually `~/.local/share/pid/simulator/`). Other simulator preferences are temporary. Command-line overrides alone leave saved preferences intact. Headless captures and benchmarks ignore saved preferences. The board stores display preferences in NVS.

## Clock and screen saver

Tap the clock beside the sliders or press **C**. Tap once or press **C** again to return. The clock hides all agent data, alerts, badges, diagnostics and navigation while the monitor keeps receiving updates. A clock opened manually stays visible until you dismiss it. Swipe sideways or press **← / →** to switch faces while the clock is showing.

| [Plain](tests/golden/clock-plain.png) | [Moon Lake](tests/golden/clock-lake.png) | [Sunrise](tests/golden/clock-sunrise.png) |
| --- | --- | --- |
| ![Plain clock](tests/golden/clock-plain.png) | ![Cabin by moonlight](tests/golden/clock-lake.png) | ![Sunrise by the lighthouse](tests/golden/clock-sunrise.png) |

By default pid shows the clock after **five idle minutes**. Active work, permission requests and errors keep the current view on screen, even on another floor. The delay starts when the last of those clears. New work or an alert brings the office back from the automatic clock. The backlight stays on.

Under **Settings → Screen saver**, choose a face and 12- or 24-hour time. Tap **When idle** to switch between **Show clock** and **Stay on**. Tap **Delay** for 1, 5, 15, 30 or 60 minutes. **Settings → Start screen → Clock** opens a clock that stays visible until tapped.

The native simulator reads the Linux desktop time. The board receives local time from the companion every two seconds over USB and keeps ticking while powered. Without a time source, set the hours and minutes on the screen. Manual time resets on loss of power. The next USB time sync takes precedence.

```sh
nix run . -- --clock plain
nix run . -- --clock lake
nix run . -- --clock sunrise
```

Use `--view saver` for the picker and `--view clock` for the saved face. For deterministic captures, `--time 22:48` sets local time at simulator time zero. Use `--time unset` to test the manual time picker.

## Build commands

```sh
nix build
nix develop -c make sim
nix develop -c make test
nix develop .#windows -c make windows
nix develop .#firmware -c make firmware
nix develop -c make release
```

Run in sequence or use `tools/all` to build all targets, test and package. The initial download needs network access and several GiB of free space. Dependencies stay under `.deps`, the Nix store and normal package caches. The firmware shell pins IDF 5.4.2, Xtensa GCC 14.2.0 and Python 3.12 with locked packages. The cross build matches upstream Rust 1.91.1 to its Windows standard library and uses MinGW. Cargo dependencies are locked. No hook installation or flashing happens during builds. Native Windows builds use the locked Cargo manifest, see the [workflow](.github/workflows/ci.yml).

```sh
build/pid-sim --demo completion --at 3980 --screenshot build/cheers.png
build/pid-sim --demo six --view terminal --screenshot build/tty.png
build/pid-sim --demo six --view scenes --screenshot build/picker.png
build/pid-sim --demo six --scene orbit --screenshot build/orbit.png
build/pid-sim --demo six --bench 720000
```

`make test` uses a private X server, sanitizer tests, a temporary provider configuration directory, a pseudo-terminal and the local UDP port. Quit any existing pid companion first. An additional OpenCode adapter fixture runs with `node tests/opencode.mjs` on a development machine with Node 22. Reference PNGs live under `tests/golden`. Inspect changed frames under `build` before deliberately running `python3 tests/review.py --update` in the pinned shell.

## Drive the simulator from an agent

After `make test`, run the Linux companion and simulator together. Use a second terminal for the injection.

```sh
companion/target/release/pid --stdout | build/pid-sim
```

```sh
echo '{"provider":"Custom","session":"a1","project":"maple","state":"reading","operation":"Files","seq":1}' | tools/inject
```

This is the live metadata input. Use the labelled demos to show fictional work. `tools/inject snapshot` converts a single event to an inspectable [wire snapshot](protocol/README.md) without running a server. For a capture, pipe the result to `build/pid-sim --screenshot build/agent.png`. Capture waits up to one second for piped input and reads up to 1 MiB. The simulator treats this input as arriving at time zero. A linked capture defaults to 7,400 ms. Use `--at 8000` to see the link time out without a heartbeat.

## Inside

* `shared/` owns state, input, animation timing, rendering and the bounded protocol. `assets/` contains original indexed sprite layers and bitmap type. One logical pixel becomes a 2 × 2 square.
* `firmware/` drives the RGB panel and USB Serial/JTAG. A second FreeRTOS task polls touch and persists settings. Only the UI task calls LVGL. PSRAM holds the RGB565 scanout, two 400 × 240 canvases and a 12-line LVGL buffer. Changed spans are invalidated in bands. No rendered frames cross USB.
* `companion/` contains the Rust aggregator, serial link, opt-in providers and Win32 tray. The release has a portable Windows executable, optional per-user installation scripts, Linux development binaries, board images, guides, notices and checksums.

To refresh the installer in a checkout after changing the companion, run `tools/all`, then `nix develop -c tools/release --update-checkout`. Review and commit the updated `windows/` files with the companion changes. The Linux CI job checks the input and binary hashes. Windows CI runs the installer from a temporary directory and tests both the bundled and freshly compiled executables with isolated provider fixtures. The bundled executable also runs against pinned Windows builds of Codex CLI, Claude Code and OpenCode with local test responses and disposable settings. See [desktop app setup](docs/integrations.md#desktop-apps) for local sessions.

The release is unsigned. Build and simulation evidence is recorded separately from the outstanding desktop, live provider and physical tests. Complete the [checklist](docs/hardware.md) before gifting.
