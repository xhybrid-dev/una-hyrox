#!/bin/bash
#
# Renders Hybrid Clock's demo faces (Libs/Core/Header/Demo.hpp) in the simulator and saves a screenshot of each.
#
#   capture_face.sh [out-dir] [scenario ...]        (default: every scenario, 0 to 7)
#
# 0 banked (Wednesday evening), 1 night, 2 ease off, 3 the plan today, 4 an engine gain, 5 a first week,
# 6 charging, 7 week closed. The simulator draws HYBRIDCLOCK_DEMO=n and ignores its service, so this checks
# the drawing, the brand fonts and the colours, not the data. Screenshots are 480 x 480 (the window is 2x).
#
# Needs Xvfb, xdotool and ImageMagick. Build first:
#   (cd x-clock/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build)
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$REPO/docs/screens}
shift || true
SCENARIOS=${*:-0 1 2 3 4 5 6 7}
BIN="$REPO/Software/Apps/LVGL-GUI/simulator/build/bin"
WATCH=${WATCH:-/tmp/hybridclock-watch}
DISP=:97

[ -x "$BIN/HybridClockSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
mkdir -p "$OUT"
rm -rf "$WATCH"
mkdir -p "$WATCH/a/b/c/d/e" "$WATCH/Output" "$WATCH/SharedData"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=""
cleanup() { [ -n "$SIMPID" ] && kill -9 $SIMPID 2>/dev/null || true; kill $XPID 2>/dev/null || true; }
trap cleanup EXIT
sleep 2

for n in $SCENARIOS; do
    LOG=/tmp/hybridclock-sim-$n.log
    ( cd "$WATCH/a/b/c/d/e" && exec env DISPLAY=$DISP HYBRIDCLOCK_DEMO=$n ${SIM_TZ:+TZ=$SIM_TZ} stdbuf -oL -eL "$BIN/HybridClockSimulator" > "$LOG" 2>&1 ) & SIMPID=$!
    sleep 3
    WID=$(DISPLAY=$DISP xdotool search --name 'Hybrid Clock' | tail -1)
    [ -n "$WID" ] || { echo "FATAL: no simulator window for scenario $n" >&2; tail -10 "$LOG" >&2; exit 1; }
    DISPLAY=$DISP timeout 10 import -window "$WID" "$OUT/f2-demo$n.png"
    echo "  scenario $n -> $OUT/f2-demo$n.png"
    kill -9 $SIMPID 2>/dev/null || true
    SIMPID=""
    sleep 1
done
