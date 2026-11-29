#!/bin/bash
#
# Runs the Clock Probe's simulator on a pretend watch and checks what the probe learns.
#
#   sim_probe.sh [scenario] [out-dir]
#
# scenario (what make_family builds, in the real format): full (default), noplan, none, bad, empty.
# It starts the simulator under Xvfb, lets the service scan and log, takes a screenshot, presses the
# wrist key (5) three times, takes another, optionally waits through a minute row (MINUTE=1, about
# 75 s), then reads the probe's own Logs/ and prints what it found. The simulator has no wrist
# sensor on a real wrist, so the raise is the SDK's key; no daily sensors, so steps read nothing.
#
# The light on a raise (Gate F0b): light.txt is written beside mode.txt, "on 3000 0 0" by default (the light on, 3 s,
# no quiet hours, because the container's clock may be at night). LIGHT_TXT="off" tries a light-off day (a control
# raise), LIGHT_TXT="on 3000 22 6" the quiet hours (SIM_TZ="UTC-6" moves only the simulator's local clock six hours
# on, so a daytime run is inside them), LIGHT_TXT="" the default (auto: on for an odd day). The simulator
# has no battery gauge with a current, so the ten-second current window cannot be sampled here (it logs burst_failed,
# the fallback); the window itself is tested on the host, and its samples are for the watch.
#
# Needs Xvfb, xdotool and ImageMagick. Build first:
#   cmake -S x-clock/Tests/Host -B x-clock/build-tests && cmake --build x-clock/build-tests
#   (cd x-clock/Tools/Probe/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build)
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=${1:-full}
OUT=${2:-$REPO/docs/screens}
BIN="$REPO/Tools/Probe/Software/Apps/LVGL-GUI/simulator/build/bin"
MAKE="$REPO/build-tests/make_family"
WATCH=${WATCH:-/tmp/clockprobe-watch-$SCEN}
DISP=:96
LOG=${SIM_LOG:-/tmp/clockprobe-sim-$SCEN.log}

[ -x "$BIN/ClockProbeSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
[ -x "$MAKE" ] || { echo "Build the host tests first ($MAKE)" >&2; exit 1; }
mkdir -p "$OUT"

# The pretend watch: the simulator's file system root is <watch>/Output, run from five folders down,
# so ../SharedData is <watch>/SharedData, as on the real watch (Docs/shared-data.md).
rm -rf "$WATCH"
mkdir -p "$WATCH/a/b/c/d/e" "$WATCH/Output"
"$MAKE" "$WATCH/SharedData" "$SCEN"
echo "${MODE_TXT:-on}" > "$WATCH/Output/mode.txt"   # the wrist sensor on, so the key is heard
LIGHT_DEFAULT="on 3000 0 0"
LIGHT_NOW=${LIGHT_TXT-$LIGHT_DEFAULT}
echo "$LIGHT_NOW" > "$WATCH/Output/light.txt"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=""
cleanup() { [ -n "$SIMPID" ] && kill -9 $SIMPID 2>/dev/null || true; kill $XPID 2>/dev/null || true; }
trap cleanup EXIT
sleep 2

: > "$LOG"
( cd "$WATCH/a/b/c/d/e" && exec env DISPLAY=$DISP ${SIM_TZ:+TZ=$SIM_TZ} stdbuf -oL -eL "$BIN/ClockProbeSimulator" >> "$LOG" 2>&1 ) & SIMPID=$!
sleep 7
WID=$(DISPLAY=$DISP xdotool search --name 'Clock Probe' | tail -1)
[ -n "$WID" ] || { echo "FATAL: no simulator window" >&2; tail -20 "$LOG" >&2; exit 1; }
snap() { DISPLAY=$DISP timeout 10 import -window "$WID" "$OUT/$1.png" 2>/dev/null; echo "  screenshot $1.png"; }

snap "f0-$SCEN-1-start"
for _ in 1 2 3; do DISPLAY=$DISP xdotool key 5; sleep 1; done
sleep 2
snap "f0-$SCEN-2-after-raises"
if [ "${MINUTE:-0}" = "1" ]; then
    echo "  waiting through a minute row..."
    sleep 75
    snap "f0-$SCEN-3-after-a-minute"
fi
kill -0 $SIMPID 2>/dev/null || { echo "FAIL: the simulator exited" >&2; tail -20 "$LOG" >&2; exit 1; }

# Stop it as the watch does for USB mode (Escape quits the simulator and the service gets its stop
# command), so the buffered rows reach the file; then read the probe's own log.
DISPLAY=$DISP xdotool key Escape
sleep 3
LOGS="$WATCH/Output/Logs"
echo
echo "== Logs the probe wrote ($LOGS)"
ls -1 "$LOGS" 2>/dev/null | sed 's/^/  /' || echo "  (none)"
echo
echo "== events.csv"
cat "$LOGS/events.csv" 2>/dev/null | cut -c1-170 | sed 's/^/  /' || true
echo
echo "== the backlight, as the simulator's mock kernel saw it"
grep -i "backlight" "$LOG" 2>/dev/null | cut -c1-150 | sed 's/^/  /' || true
echo
for f in "$LOGS"/scan_*.txt; do
    [ -f "$f" ] || continue
    echo "== $(basename "$f")"
    cut -c1-170 "$f" | sed 's/^/  /'
done
if [ "${MINUTE:-0}" = "1" ]; then
    echo
    echo "== min_*.csv"
    cat "$LOGS"/min_*.csv 2>/dev/null | cut -c1-200 | sed 's/^/  /' || true
fi

# A few plain checks.
echo
echo "== checks"
fail=0
check() { if eval "$2"; then echo "  PASS  $1"; else echo "  FAIL  $1"; fail=1; fi; }
check "the probe wrote its own folder" "[ -s \"$LOGS/state.txt\" ]"
check "a scan was logged" "grep -q ',scan,' \"$LOGS/events.csv\" 2>/dev/null"
case "$SCEN" in
    full|noplan)
        check "all twelve known files found" "grep -q 'scan,start: 11 of 12 found' \"$LOGS/events.csv\" || grep -q 'scan,start: 12 of 12 found' \"$LOGS/events.csv\""
        check "the full dump has the family's text" "grep -q 'file act_run: exists' \"$LOGS\"/scan_*.txt"
        check "weighins.csv is listed but never read" "grep -q 'file weighins: exists.*size only' \"$LOGS\"/scan_*.txt && ! grep -q 'date,time,kg' \"$LOGS\"/scan_*.txt"
        check "three wrist raises were logged" "[ \$(grep -c ',wrist,' \"$LOGS/events.csv\") -ge 3 ]"
        check "light.txt was read" "grep -q ',light_mode,' \"$LOGS/events.csv\""
        if [ "$LIGHT_NOW" = "$LIGHT_DEFAULT" ]; then
            check "the first raise asked for the light, 3000 ms" "grep -q ',light,sent send_ok=1 timeout_ms=3000' \"$LOGS/events.csv\""
            check "the next two raises, a second apart, were debounced" "[ \$(grep -c ',light,skip=debounce' \"$LOGS/events.csv\") -eq 2 ]"
            check "the mock kernel received a backlight request of 3000 ms from the service" "grep -q 'Backlight::on.*timeout = 3000' \"$LOG\""
            check "the current window fell back cleanly (no gauge in the simulator)" "grep -q ',burst_failed,' \"$LOGS/events.csv\" && ! grep -q ',burst,' \"$LOGS/events.csv\""
        elif [ "$LIGHT_NOW" = "off" ]; then
            check "a light-off day sends nothing" "! grep -q ',light,sent' \"$LOGS/events.csv\" && ! grep -q 'Backlight::on.*timeout = 3000' \"$LOG\""
            # "off" outranks "debounce" in the decision, so the later raises read skip=off; the control sample's own
            # debounce keeps them from sampling again.
            check "the first raise is a control sample, the next two are skipped as off" "grep -q ',light,control' \"$LOGS/events.csv\" && [ \$(grep -c ',light,skip=off' \"$LOGS/events.csv\") -eq 2 ]"
        elif [ "$LIGHT_NOW" = "on 3000 22 6" ]; then
            hr=$(env ${SIM_TZ:+TZ=$SIM_TZ} date +%H); hr=$((10#$hr))
            if [ $hr -ge 22 ] || [ $hr -lt 6 ]; then
                check "inside the quiet hours nothing is sent" "[ \$(grep -c ',light,skip=quiet' \"$LOGS/events.csv\") -ge 3 ] && ! grep -q ',light,sent' \"$LOGS/events.csv\""
            else
                check "outside the quiet hours the first raise is sent" "grep -q ',light,sent' \"$LOGS/events.csv\""
            fi
        fi
        ;;
    empty)
        check "no files found, no crash" "grep -q 'scan,start: 0 of 12 found; 0 bad; list no/no' \"$LOGS/events.csv\""
        ;;
    none)
        # Only the SDK's stride.json (one of the twelve): the shared folder lists, HybridX is missing.
        check "one file found, HybridX missing, no crash" "grep -q 'scan,start: 1 of 12 found; 0 bad; list ok/no' \"$LOGS/events.csv\""
        ;;
    bad)
        check "bad files are reported, not mistaken for missing" "grep -q 'bad' \"$LOGS/events.csv\" && grep -q 'bad format' \"$LOGS\"/scan_*.txt"
        ;;
esac
echo
[ $fail -eq 0 ] && echo "ALL CHECKS PASSED" || { echo "SOME CHECKS FAILED (service log: $LOG)"; exit 1; }
