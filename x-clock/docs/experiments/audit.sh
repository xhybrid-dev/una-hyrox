#!/bin/bash
#
# The text-fit audit: every row of text the face can show, in its worst case, measured with LVGL and the real
# brand fonts against the disc (clear of the rim's bars and the movement hairline) and against its neighbours.
#
#   audit.sh
#
# Runs the simulator with HYBRIDCLOCK_AUDIT=1 (Gui/src/Audit.cpp): it prints a PASS or FAIL for each row and each
# neighbouring pair, and exits non-zero if any fails. Run it after any change to a screen's text, font or layout.
# Needs Xvfb (LVGL's simulator opens a window even to measure). Build first:
#   (cd x-clock/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build)
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
BIN="$REPO/Software/Apps/LVGL-GUI/simulator/build/bin"
WATCH=${WATCH:-/tmp/hybridclock-audit}
DISP=:93

[ -x "$BIN/HybridClockSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
rm -rf "$WATCH"
mkdir -p "$WATCH/a/b/c/d/e" "$WATCH/Output" "$WATCH/SharedData"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
trap 'kill $XPID 2>/dev/null || true' EXIT
sleep 2
cd "$WATCH/a/b/c/d/e"
set +e
DISPLAY=$DISP HYBRIDCLOCK_AUDIT=1 timeout 60 "$BIN/HybridClockSimulator" 2>/dev/null | sed -n '/^Hybrid Clock text-fit audit/,$p'
STATUS=${PIPESTATUS[0]}
exit $STATUS
