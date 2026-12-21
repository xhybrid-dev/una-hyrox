#!/bin/bash
#
# Runs Hybrid Clock's simulator on a pretend watch (the real service, the real files in the real formats) and
# checks what the face does with them.
#
#   sim_face.sh [scenario] [out-dir]
#
# scenario (what make_face_family builds): full (default), banked, plan, rest, ease, easeplan, status, engine, race,
# closed, fresh, morning, drained, stale, charging (X Energy, F5), empty, bad. The simulator starts under Xvfb; the service reads the family, builds the face and logs the voice; a
# screenshot is taken at the start, again a moment after the first wrist raise (key 5) while the wake flourish is
# drawing, and again once it is whole; two more raises a second apart are debounced; then Escape stops it as USB
# mode does, and the face's own Logs/face_events.csv is read and checked.
#
# The pretend watch's clock is this machine's, moved by SIM_TZ for the simulator AND the files (the default
# UTC-12 puts a container at 22:50 UTC at 10:50 the next day, a Wednesday here; UTC+3 gives 19:50 for "STILL ON";
# UTC-6 at 22:50 gives 16:50). FACE_TXT is written to face.txt (e.g. FACE_TXT="light = off").
# The simulator has no daily sensors, so the movement hairline reads what its settings mock gives (nothing).
#
# Needs Xvfb, xdotool and ImageMagick. Build first:
#   cmake -S x-clock/Tests/Host -B x-clock/build-tests && cmake --build x-clock/build-tests
#   (cd x-clock/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build)
set -eu

REPO=$(cd "$(dirname "$0")/../.." && pwd)
SCEN=${1:-full}
OUT=${2:-$REPO/docs/screens}
BIN="$REPO/Software/Apps/LVGL-GUI/simulator/build/bin"
MAKE="$REPO/build-tests/make_face_family"
WATCH=${WATCH:-/tmp/hybridclock-live-$SCEN}
DISP=:95
LOG=${SIM_LOG:-/tmp/hybridclock-live-$SCEN.log}
# Without SIM_TZ the simulator's local time is moved to about 11:00 (before 19:00, so the plan says its kind, not STILL ON; not
# night), whatever the container's clock says. POSIX TZ counts west: "UTC-3" is three hours ahead of UTC.
if [ -z "${SIM_TZ+x}" ]; then
    H=$(date -u +%H); H=$((10#$H))
    N=$(( (11 - H + 24) % 24 ))
    [ $N -gt 12 ] && N=$((N - 24))
    if [ $N -gt 0 ]; then TZ_USE="UTC-$N"; elif [ $N -lt 0 ]; then TZ_USE="UTC+$((-N))"; else TZ_USE="UTC0"; fi
    DEFAULT_TZ=1
else
    TZ_USE=$SIM_TZ
    DEFAULT_TZ=0
fi

[ -x "$BIN/HybridClockSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
[ -x "$MAKE" ] || { echo "Build the host tests first ($MAKE)" >&2; exit 1; }
mkdir -p "$OUT"

# The pretend watch: the simulator's file system root is <watch>/Output, run from five folders down, so
# ../SharedData is <watch>/SharedData, as on the real watch (Docs/shared-data.md).
rm -rf "$WATCH"
mkdir -p "$WATCH/a/b/c/d/e" "$WATCH/Output"
env ${TZ_USE:+TZ=$TZ_USE} "$MAKE" "$WATCH/SharedData" "$SCEN"
[ -n "${FACE_TXT:-}" ] && printf '%s\n' "$FACE_TXT" > "$WATCH/Output/face.txt"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=""
cleanup() { [ -n "$SIMPID" ] && kill -9 $SIMPID 2>/dev/null || true; kill $XPID 2>/dev/null || true; }
trap cleanup EXIT
sleep 2

: > "$LOG"
( cd "$WATCH/a/b/c/d/e" && exec env DISPLAY=$DISP ${TZ_USE:+TZ=$TZ_USE} stdbuf -oL -eL "$BIN/HybridClockSimulator" >> "$LOG" 2>&1 ) & SIMPID=$!
sleep 6
WID=$(DISPLAY=$DISP xdotool search --name 'Hybrid Clock' | tail -1)
[ -n "$WID" ] || { echo "FATAL: no simulator window" >&2; tail -20 "$LOG" >&2; exit 1; }
snap() { DISPLAY=$DISP timeout 10 import -window "$WID" "$OUT/$1.png" 2>/dev/null; echo "  screenshot $1.png"; }

snap "f2-$SCEN-1-start"
DISPLAY=$DISP xdotool key 5
sleep 0.4
snap "f2-$SCEN-2-flourish"
sleep 2
snap "f2-$SCEN-3-after"
for _ in 1 2; do DISPLAY=$DISP xdotool key 5; sleep 1; done
sleep 1
kill -0 $SIMPID 2>/dev/null || { echo "FAIL: the simulator exited" >&2; tail -20 "$LOG" >&2; exit 1; }

# Stop it as the watch does for USB mode, so the buffered log reaches the file.
DISPLAY=$DISP xdotool key Escape
sleep 3
FILES="$WATCH/Output"
EV="$FILES/Logs/face_events.csv"
echo
echo "== face_events.csv"
cut -c1-170 "$EV" 2>/dev/null | sed 's/^/  /' || echo "  (none)"
echo
echo "== the backlight, as the simulator's mock kernel saw it"
grep -i "backlight" "$LOG" 2>/dev/null | cut -c1-150 | sed 's/^/  /' || true
echo
echo "== history.txt"
cat "$FILES/history.txt" 2>/dev/null | sed 's/^/  /' || echo "  (none)"

echo
echo "== checks"
fail=0
check() { if eval "$2"; then echo "  PASS  $1"; else echo "  FAIL  $1"; fail=1; fi; }
check "the face wrote its own log" "[ -s \"$EV\" ]"
check "it started and stopped cleanly" "grep -q ',start,' \"$EV\" && grep -q ',stop,' \"$EV\""
check "it read the family" "grep -q ',read,' \"$EV\""
LOCAL_HOUR=$(env ${TZ_USE:+TZ=$TZ_USE} date +%H); LOCAL_HOUR=$((10#$LOCAL_HOUR))
NIGHT=0
{ [ $LOCAL_HOUR -ge 22 ] || [ $LOCAL_HOUR -lt 6 ]; } && NIGHT=1
if [ -z "${FACE_TXT:-}" ] && [ $NIGHT -eq 1 ]; then
    check "at night (local hour $LOCAL_HOUR) no raise lights the screen: all three skipped as quiet" "[ \$(grep -c ',light,skip=quiet' \"$EV\") -eq 3 ] && ! grep -q ',light,sent' \"$EV\""
    check "the night is silent" "grep -q ',view,silent' \"$EV\""
elif [ -z "${FACE_TXT:-}" ]; then
    check "the first raise asked for the light, 3000 ms" "grep -q ',light,sent ok=1 ms=3000' \"$EV\""
    check "the next two raises, a second apart, were debounced" "[ \$(grep -c ',light,skip=debounce' \"$EV\") -eq 2 ]"
    check "the mock kernel received the backlight request" "grep -q 'Backlight::on.*timeout = 3000' \"$LOG\""
    check "the GUI was told to play the wake flourish" "grep -q 'wake flourish' \"$LOG\""
fi
view() { check "the voice says: $1" "grep -q \",view,$2\" \"$EV\""; }
WEEKDAY=$(env ${TZ_USE:+TZ=$TZ_USE} date +%u)   # 1 Monday .. 7 Sunday: the counts and names below are for a Wednesday
if [ $DEFAULT_TZ -eq 1 ] && [ $NIGHT -eq 0 ]; then
    [ "$WEEKDAY" != "3" ] && echo "  (the voice checks that name a weekday or count the week are for a Wednesday, and are skipped: it is day $WEEKDAY)"
    case "$SCEN" in
        full|plan)  view "TEMPO, the plan's session" "plan head=TEMPO line=20 min 4:16/km" ;;
        banked)     [ "$WEEKDAY" = "3" ] && view "DONE, 3 of 4" "done head=DONE line=3 of 4 this week" ;;
        rest)       [ "$WEEKDAY" = "3" ] && view "REST UP, the next session named" "rest_up head=REST UP line=Next: Thu Long run" ;;
        ease)       view "WORK IS DONE (ease off), with no plan to say otherwise" "ease_off head=WORK IS DONE line=Focus on recovery" ;;
        easeplan)   view "TEMPO: the plan's session outranks WORK IS DONE" "plan head=TEMPO line=20 min 4:16/km" ;;
        status)     [ "$WEEKDAY" = "3" ] && view "the week's count and form, with no plan" "status head=2 OF 4 line=Form" ;;
        engine)     view "ENGINE +1.0" "engine head=ENGINE +1.0" ;;
        race)       view "3 DAYS OUT" "race head=3 DAYS OUT" ;;
        closed)     [ "$WEEKDAY" -ge 3 ] && view "WEEK COMPLETE" "week_closed head=WEEK COMPLETE" ;;
        fresh)      view "FRESH LEGS" "fresh_legs head=FRESH LEGS" ;;
        empty|bad)  view "FIRST X, a watch with nothing yet" "first_x head=FIRST X" ;;
    esac
fi
# X Energy (F5): what the service built from energy_now.json, whatever the weekday.
energy() { check "X Energy: $1" "grep -q \",energy,$2\" \"$EV\""; }
case "$SCEN" in
    morning)  energy "the gauge at 84, and last night in the bottom row (readiness 74, 6h32, 1h28 short)" \
                     "84 shown=1 bottom=morning ready=74 asleep=392 short=88" ;;
    drained)  energy "the gauge at 14, VO2max in the bottom row (no night in the file)" "14 shown=1 bottom=vo2"
              [ $NIGHT -eq 0 ] && view "TIME FOR REST" "rest head=TIME FOR REST line=Energy 14; drained" ;;
    stale)    energy "a file two hours old draws nothing" "none bottom=vo2"
              check "the read saw it was stale" "grep -q 'energy=14(stale)' \"$EV\""
              check "and no TIME FOR REST" "! grep -q 'head=TIME FOR REST' \"$EV\"" ;;
    charging) energy "charging: the track only" "14 shown=0 bottom=vo2"
              check "and no TIME FOR REST" "! grep -q 'head=TIME FOR REST' \"$EV\"" ;;
    *)        energy "no X Energy, nothing of its own" "none bottom=vo2" ;;
esac
echo
[ $fail -eq 0 ] && echo "ALL CHECKS PASSED" || { echo "SOME CHECKS FAILED (simulator log: $LOG)"; exit 1; }
