#!/usr/bin/env bash
set -euo pipefail
# Exercise the SDL event path on a private X server.
root="$PWD"
work=$(mktemp -d "$root/build/sdl.XXXXXXXX")
cd "$work"
mkdir build
unset WAYLAND_DISPLAY
export XDG_DATA_HOME="$PWD/build/sdl-data"
prefs="$XDG_DATA_HOME/pid/simulator/scene"
clock="$XDG_DATA_HOME/pid/simulator/clock"
rm -f "$prefs" "$clock"
export SDL_VIDEODRIVER=x11 SDL_VIDEO_DRIVER=x11 SDL_RENDER_DRIVER=software
Xvfb -displayfd 3 -screen 0 1024x768x24 -nolisten tcp 3>build/xdisplay >build/xserver.log 2>&1 &
xpid=$!
cleanup_sdl_test() {
  if [[ -n ${sim:-} ]]; then kill "$sim" 2>/dev/null || true; fi
  kill "$xpid" 2>/dev/null || true
  cd "$root"
  rm -rf -- "$work"
}
trap cleanup_sdl_test EXIT
sleep 1
export DISPLAY=":$(cat build/xdisplay)"
"$root/build/pid-sim" --demo six --time 22:48 &
sim=$!
sleep 1
id=$(xdotool search --name 'pid  /  agent monitor' |head -1)
xdotool windowfocus "$id" mousemove --window "$id" 274 455 click 1
sleep 0.2
xdotool mousemove --window "$id" 606 455 click 1
sleep 0.2
xdotool mousemove --window "$id" 175 320 click 1
sleep 0.2
test "$(cat "$prefs")" = 2
xdotool key Right
sleep 0.2
test "$(cat "$prefs")" = 3
# Match actual SDL clock output against the no-metadata reference, then
# change faces using the keyboard and verify the setting survives a restart.
xdotool mousemove --window "$id" 665 451 click 1
sleep 0.4
xdotool key F12
sleep 0.3
cmp build/capture.png "$root/tests/golden/clock-plain.png"
xdotool key Right
sleep 0.2
test -s "$clock"
xdotool key c
sleep 0.2
xdotool key s
sleep 0.4
xdotool key F12
sleep 0.2
xdotool key Escape
wait "$sim"
unset sim
test -s build/capture.png
# Restart and cycle from the persisted Orbit back to Night Shift.
"$root/build/pid-sim" --demo empty &
sim=$!
sleep 1
id=$(xdotool search --name 'pid  /  agent monitor' |head -1)
xdotool windowfocus "$id" key c
sleep 0.2
xdotool key Left
sleep 0.2
python3 -c 'import sys;assert open(sys.argv[1],"rb").read()[0]==0' "$clock"
xdotool key c
sleep 0.2
xdotool key Right
sleep 0.2
xdotool key Escape
wait "$sim"
unset sim
test "$(cat "$prefs")" = 0
