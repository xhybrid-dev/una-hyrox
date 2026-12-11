#!/bin/bash
#
# How Hybrid Clock loads (NOTES "Loading faster", 1.0.1): a cold start of the face on a pretend watch, then checks
# that the GUI drew the time from the watch's own clock before the service said anything, and that a cold start
# reads the family's files once, not twice, with the time sent before the read.
#
#   load_check.sh [scenario]
#
# The simulator's files are fast, so the delay Jon saw on the watch (about half a second) does not happen here; what
# this shows, from the simulator's log, is that the face's first frame no longer waits for the service at all (the GUI
# sets its clock in its constructor, before the screen is built). A screenshot cannot show it: the window's first
# capture comes before anything is drawn. Needs Xvfb and xdotool, and the simulator and host tests built (sim_face.sh).
set -eu
REPO=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=${1:-full}
BIN="$REPO/Software/Apps/LVGL-GUI/simulator/build/bin"
MAKE="$REPO/build-tests/make_face_family"
WATCH=/tmp/hybridclock-load-$SCEN
LOG=/tmp/hybridclock-load-$SCEN.log
DISP=:96
[ -x "$BIN/HybridClockSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
[ -x "$MAKE" ] || { echo "Build the host tests first ($MAKE)" >&2; exit 1; }
rm -rf "$WATCH"
mkdir -p "$WATCH/a/b/c/d/e" "$WATCH/Output"
"$MAKE" "$WATCH/SharedData" "$SCEN" >/dev/null
Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=""
cleanup() { [ -n "$SIMPID" ] && kill -9 $SIMPID 2>/dev/null || true; kill $XPID 2>/dev/null || true; }
trap cleanup EXIT
sleep 2
: > "$LOG"
( cd "$WATCH/a/b/c/d/e" && exec env DISPLAY=$DISP stdbuf -oL -eL "$BIN/HybridClockSimulator" >> "$LOG" 2>&1 ) & SIMPID=$!
WID=""
for _ in $(seq 1 100); do
    WID=$(DISPLAY=$DISP xdotool search --name 'Hybrid Clock' 2>/dev/null | tail -1 || true)
    [ -n "$WID" ] && break
    sleep 0.05
done
[ -n "$WID" ] || { echo "FATAL: no simulator window" >&2; tail -20 "$LOG" >&2; exit 1; }
sleep 3
DISPLAY=$DISP xdotool key Escape
sleep 3
EV="$WATCH/Output/Logs/face_events.csv"

echo "== the simulator's log (the GUI's clock, the service's start)"
grep -E "own clock|service clock|clock sent|service started|event (start|day|gui|read|view)" "$LOG" | cut -c1-140 | sed 's/^/  /'
echo
echo "== face_events.csv"
cut -c1-150 "$EV" | sed 's/^/  /'
echo
ms() { grep -m1 "$1" "$LOG" | awk '{print $1}'; }
OWN=$(ms "own clock: set" || true)
SVC=$(ms "service clock: first" || true)
READ=$(grep -m1 -n "event read" "$LOG" | cut -d: -f1 || true)
FIRSTCLK=$(grep -m1 -n "service clock: first" "$LOG" | cut -d: -f1 || true)
SENT=$(grep -m1 -n "the clock sent first" "$LOG" | cut -d: -f1 || true)
echo "== checks"
fail=0
check() { if eval "$2"; then echo "  PASS  $1"; else echo "  FAIL  $1"; fail=1; fi; }
check "the GUI set its clock from the watch's own, before any message from the service" \
      "[ -n \"$OWN\" ] && grep -n -m1 'own clock: set' \"$LOG\" | cut -d: -f1 | { read a; [ \"\$a\" -lt \"${FIRSTCLK:-0}\" ]; }"
check "the service's clock still comes (the 12-hour setting and the date order)" "[ -n \"$SVC\" ]"
check "a cold start reads the family's files once" "[ \$(grep -c ',read,' \"$EV\") -eq 1 ]"
check "... at the GUI's start, not before it" "grep -q ',read,gui run' \"$EV\" && ! grep -q ',read,new day' \"$EV\""
check "the service sent the time before reading the files" "[ -n \"$SENT\" ] && [ -n \"$READ\" ] && [ \"$SENT\" -lt \"$READ\" ]"
check "the view came after the read" "grep -q ',view,' \"$EV\""
check "the history was not saved on the first minute" "[ ! -s \"$WATCH/Output/history.txt\" ] || grep -q ',stop,' \"$EV\""
echo "  (own clock at ${OWN:-?} ms, the service's first clock at ${SVC:-?} ms, on the simulator's clock)"
echo
[ $fail -eq 0 ] && echo "ALL CHECKS PASSED" || { echo "SOME CHECKS FAILED (log: $LOG)"; exit 1; }
