#!/bin/bash
#
# The text-fit audit: run the simulator with XENERGY_AUDIT=1, which hands every
# screen its worst case (the longest states and words, 23h 59m everywhere,
# 255.0 bpm, every list page full, the check-in's longest feel) and checks every
# label of ours with LVGL's own text measure: inside its box, clear of the bezel
# arcs, and not touching another (gui/Audit.hpp). Prints a line per screen and
# exits 1 if anything overflows. Needs Xvfb. Build the simulator first. Takes
# about 30 seconds.
#
# Usage:  UNA_SDK=/path/to/una-sdk ./audit.sh
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
BIN="$HERE/../../Software/Apps/LVGL-GUI/simulator/build/bin"
DISP=:${DISP:-96}

[ -x "$BIN/XEnergySimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
trap 'kill $XPID 2>/dev/null' EXIT
sleep 2

cd "$BIN" || exit 1
OUT=$(DISPLAY=$DISP XENERGY_AUDIT=1 timeout 60 ./XEnergySimulator 2>&1)
STATUS=$?
echo "$OUT" | grep -E "AUDIT|Audit::check"
exit $STATUS
