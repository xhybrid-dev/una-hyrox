#!/bin/bash
#
# X Energy's screens in the simulator, by key presses, cut to the round face, into
# docs/screens/sl2-*.png (x-energy/docs/NOTES.md, "SL2"). Four pretend watches from Jon's probe
# week (build-tests/make_watch), each run at its own time with faketime:
#   A  09:30 on Friday 5 December, the whole week and a check-in: Energy with this morning's
#      readiness, Last night and its two detail pages, Today and its list, the menu, the four
#      Trends pages, a check-in by keys (Good, caffeine, Save), Settings (Battery saver on, the
#      sleep need to 8h 15m) and About; then the files those keys wrote are checked;
#   B  03:30 the same night: asleep, and Last night "so far";
#   C  09:30, only the last two days: a new wearer, still learning;
#   D  now, an empty watch: the first start.
# Build first: the simulator (Software/Apps/LVGL-GUI/simulator/build) and build-tests' make_watch.
# Needs Xvfb, xdotool, ImageMagick and faketime. It replaces Software/Output. About 2 minutes.
# Usage:  ./capture_screens.sh [output-dir]   (LOGS=dir keeps the simulator logs; else a temporary folder)
set -u

APP=$(cd "$(dirname "$0")/../.." && pwd)   # x-energy/
BIN="$APP/Software/Apps/LVGL-GUI/simulator/build/bin"
OUTPUT="$APP/Software/Output"
WEEK="$APP/Tests/Host/fixtures/probe-week"
OUT=${1:-$APP/docs/screens}
DISP=:${DISP:-94}
WORK=$(mktemp -d)
LOGS=${LOGS:-$WORK}
mkdir -p "$OUT" "$LOGS"
FAIL=0

for tool in Xvfb xdotool convert; do
    command -v $tool >/dev/null || { echo "needs $tool" >&2; exit 1; }
done
FAKETIME_LIB=$(ls /usr/lib/*/faketime/libfaketimeMT.so.1 /usr/lib/faketime/libfaketimeMT.so.1 2>/dev/null | head -1)
[ -n "$FAKETIME_LIB" ] || { echo "needs libfaketime (apt-get install faketime)" >&2; exit 1; }
[ -x "$BIN/XEnergySimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
[ -x "$APP/build-tests/make_watch" ] || { echo "Build the host tools first (build-tests)" >&2; exit 1; }

convert -size 520x520 xc:'#1b1f22' -fill black -draw "circle 259.5,259.5 259.5,20" -transparent black \
    -fill none -stroke '#3a4044' -strokewidth 5 -draw "circle 259.5,259.5 259.5,17" "$WORK/bezel.png"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=
trap 'kill $XPID $SIMPID 2>/dev/null' EXIT
sleep 2

utc() { date -u -d "$1" +%s; }
watch() {   # watch <end UTC> [make_watch options]: a fresh pretend watch in Software/Output
    rm -rf "$OUTPUT"; mkdir -p "$OUTPUT"
    "$APP/build-tests/make_watch" "$WEEK" "$OUTPUT" --end "$@" > "$WORK/make_watch.log" || { cat "$WORK/make_watch.log"; FAIL=1; }
}
run() {   # run <faketime start | now> <log name>
    cd "$BIN"
    # libfaketime loaded directly (the faketime command forks, and stopping it would orphan the
    # simulator): the wall clock starts at $1 and runs on; the monotonic clock stays real.
    if [ "$1" = now ]; then
        DISPLAY=$DISP ./XEnergySimulator > "$LOGS/$2.log" 2>&1 & SIMPID=$!
    else
        DISPLAY=$DISP LD_PRELOAD="$FAKETIME_LIB" FAKETIME="@$1" FAKETIME_DONT_FAKE_MONOTONIC=1 \
            ./XEnergySimulator > "$LOGS/$2.log" 2>&1 & SIMPID=$!
    fi
    sleep 4
    WID=$(DISPLAY=$DISP xdotool search --name 'X Energy' | head -1)
}
stop() { kill $SIMPID 2>/dev/null; sleep 1.5; kill -9 $SIMPID 2>/dev/null; wait $SIMPID 2>/dev/null; }
key() { DISPLAY=$DISP xdotool key --window "$WID" "$1"; sleep "${2:-1.0}"; }
snap() {
    DISPLAY=$DISP import -window "$WID" "$WORK/raw.png" 2>/dev/null
    convert "$WORK/raw.png" -background black -gravity center -extent 520x520 "$WORK/bezel.png" -composite "$OUT/$1.png"
}
expect() {   # expect <file> <pattern> <what>
    if grep -q -- "$2" "$1" 2>/dev/null; then echo "PASS  $3"; else echo "FAIL  $3 (no \"$2\" in $1)"; FAIL=1; fi
}

# Keys: 1 L1, 2 L2, 3 R1, 4 R2.

# -- A: a morning on Jon's week -------------------------------------------------------------------
watch "$(utc '2026-12-05 09:30')" --checkin
run '2026-12-05 09:30:40' sl2-a
snap sl2-01-home-morning
key 2; snap sl2-02-night
key 3; snap sl2-03-night-sleep
key 2; snap sl2-04-night-heart
key 4; key 2; snap sl2-05-today
key 3; snap sl2-06-today-list
key 4; key 2; snap sl2-07-home-again
key 3; snap sl2-08-menu
key 3; snap sl2-09-trends-sleep
key 2; snap sl2-10-trends-heart
key 2; snap sl2-11-trends-waking
key 2; snap sl2-12-trends-regularity
key 4; key 2 1.2; key 3; snap sl2-13-checkin-feel
key 2 1.2; snap sl2-14-checkin-good
key 3; snap sl2-15-checkin-tags
key 2 1.2; key 3; snap sl2-16-checkin-caffeine
key 1 1.2; key 3 1.5; snap sl2-17-today-checked-in
key 4; key 3; key 2 1.2; snap sl2-18-menu-settings   # the menu opens where it was left: Check-in
key 3; snap sl2-19-settings
key 3 1.5; snap sl2-20-settings-saver-on
key 2 1.2; key 3; snap sl2-21-need
key 1 0.5; snap sl2-22-need-8h15
key 3 1.5; snap sl2-23-settings-need
key 2 1.2; key 3; snap sl2-24-about
stop
expect "$OUTPUT/app_config.json" '"batterySaver":true' "A: Battery saver on, in app_config.json"
expect "$OUTPUT/app_config.json" '"sleepNeedMin":495' "A: the sleep need, 8h 15m, in app_config.json"
expect "$OUTPUT/Data/checkins.csv" ',4,1$' "A: the check-in, Good with caffeine, in checkins.csv"
expect "$OUTPUT/Data/events.csv" ',saver,1,' "A: the saver's event"
expect "$LOGS/sl2-a.log" 'start 2:' "A: the service picked the week up"

# -- B: asleep, the night so far -------------------------------------------------------------------
watch "$(utc '2026-12-05 03:30')"
run '2026-12-05 03:30:40' sl2-b
snap sl2-25-home-asleep
key 2; snap sl2-26-night-so-far
key 3; snap sl2-27-night-so-far-sleep
stop

# -- C: a new wearer ---------------------------------------------------------------------------------
watch "$(utc '2026-12-05 09:30')" --days 2
run '2026-12-05 09:30:40' sl2-c
snap sl2-28-home-learning
key 2; snap sl2-29-night-learning
key 2; snap sl2-30-today-learning
key 3; snap sl2-31-today-list-learning
stop

# -- D: the first start ---------------------------------------------------------------------------------
rm -rf "$OUTPUT"
run now sl2-d
snap sl2-32-home-first-start
key 2; snap sl2-33-night-none
key 2; snap sl2-34-today-none
stop
expect "$OUTPUT/Data/events.csv" ',start,1,' "D: the first start's event"
[ -f "$OUTPUT/Data/state.bin" ] && echo "PASS  D: state.bin written" || { echo "FAIL  D: no state.bin"; FAIL=1; }

if [ $FAIL -eq 0 ]; then
    [ "$LOGS" = "$WORK" ] && rm -rf "$WORK"
    echo "ALL PASS"
else
    echo "SOME FAILED (the simulator logs: $LOGS)"
fi
exit $FAIL
