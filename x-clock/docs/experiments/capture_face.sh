#!/bin/bash
#
# Renders Hybrid Clock's demo faces (Libs/Core/Header/Demo.hpp) in the simulator and saves a screenshot of each.
#
#   capture_face.sh [out-dir] [scenario ...]        (default: every scenario, 0 to 13)
#
# 0 done (Wednesday evening), 1 night, 2 ease off, 3 the plan today, 4 an engine gain, 5 a first week,
# 6 charging, 7 week complete, 9 the status with no plan, 8 as 0 on a watch set to 12 hour time and month before day;
# with X Energy (F5): 10 a morning, 11 a drained afternoon, 12 an evening, 13 a night over the need. The simulator draws HYBRIDCLOCK_DEMO=n and ignores its service, so this checks
# the drawing, the brand fonts and the colours, not the data. Screenshots are 480 x 480 (the window is 2x).
#
# Needs Xvfb, xdotool and ImageMagick. Build first:
#   (cd x-clock/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build)
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
OUT=${1:-$REPO/docs/screens}
shift || true
SCENARIOS=${*:-0 1 2 3 4 5 6 7 8 9 10 11 12 13}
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

# Every pixel of every capture must be one of the panel's four levels a channel (0, 85, 170, 255): the colours
# are on the watch's grid and nothing is blended.
fail=0
for n in $SCENARIOS; do
    f="$OUT/f2-demo$n.png"
    bad=$(convert "$f" -depth 8 -format %c histogram:info:- | python3 -c "
import re, sys
bad = 0
for line in sys.stdin:
    m = re.search(r'\\(\\s*(\\d+),\\s*(\\d+),\\s*(\\d+)', line)
    if m and any(int(c) not in (0, 85, 170, 255) for c in m.groups()):
        bad += 1
print(bad)")
    if [ "$bad" = "0" ]; then echo "  PASS  scenario $n: every colour is on the grid"; else echo "  FAIL  scenario $n: $bad off-grid colours"; fail=1; fi
done
exit $fail
