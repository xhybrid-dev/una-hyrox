#!/bin/bash
#
# X Training in the PC simulator: today's planned session, end to end (TP2; TP3's Today;
# TP4's activity link).
#
# Makes a pretend watch on which today is a quality day of a plan already under
# way, opens the app, checks that Today offers today's session, runs it through
# the SDK's workout engine (stepping through the steps with the lap button,
# R2, as a runner may), saves it, and reports what the service logged, the
# plan file, the FIT file decoded (the workout and its targets, a lap per
# step, the session), and checks the activity link Streak reads (TP4).
#
# The pretend watch: app_config.json for the 10K plan at level 2 with a 22:00
# 5K, on four days placed so that today is the first quality day; and a
# plan.json whose calendar started WEEK weeks ago, so today is in week WEEK+1
# (default 4: week 5, "INT 5 x 3"). The service keeps that plan because the
# phone's settings match it.
#
# As X Run's sim_run.sh: Xvfb for a display, xdotool for the buttons (keys 1..4
# are L1, L2, R1, R2), ImageMagick's import for frames, and fitdecode for the
# file. Build the simulator first (its CMakeLists.txt).
#
# Usage:  UNA_SDK=/path/to/una-sdk ./sim_plan.sh [shots-dir]
#   WEEK=n     weeks the plan has run (0-9);
#   STEP_SECS  seconds to run each step before pressing R2 (default 12);
#   PLAN=2     the half-marathon plan instead (12 weeks).
#   TREADMILL=1  a treadmill session (NOTES "Treadmill sessions"): the main menu's Treadmill switch is turned
#              on, Today starts with no GPS fix, and after Save the console's distance is answered:
#              TREAD_TENTHS presses of L2 (default 2, +0.20), R1, TREAD_FINE presses of L2 (default 3,
#              +0.03), R1; TREAD_SKIP=1 presses R2 instead (the run's own total stands). The .fit is then
#              checked by fit_treadmill_plan_report.py: sub_sport treadmill, no positions, and each
#              designated step's lap = its assumed belt speed x its time.
#   REPS_BY_DISTANCE=1  the watch setting "Reps by distance" on, so the reps are distance steps.
#   REVIEW=1   (TP8) how it went and the runner's feel: today is an easy run (week 1, Wednesday), run for STEP_SECS
#              (default 1070 s, just over half of its 35 minutes, so that it counts), then the Feel screen is answered with FEEL
#              (fresh, good, steady, tired, spent or skip; default tired) and the summary's How it went face is
#              captured. reviews.json is then read back by build-tests/review_print: the session judged, too fast
#              (the simulator's GPS runs about 5 m/s, quicker than any easy pace), and the feel kept. About 20 minutes.
#   AUTO=1     (with TREADMILL=1) let each distance-ended step end by itself, as a runner's would, and skip
#              the others with the lap button after AUTO_SKIP_SECS (default 5): with WEEK=2 (the 400 m
#              repetitions) the 400 m reps and jogs take about 22 minutes, a little under half the session
#              (it counts from half its planned time: AUTO_SKIP_SECS=120 does, in about 26 minutes). The rule is that each ends when speed x time reaches its distance.
set -u
SHOTS=${1:-}
REVIEW=${REVIEW:-0}
WEEK=${WEEK:-$([ "$REVIEW" = 1 ] && echo 0 || echo 4)}
STEP_SECS=${STEP_SECS:-$([ "$REVIEW" = 1 ] && echo 1070 || echo 12)}
FEEL=${FEEL:-tired}
PLAN=${PLAN:-1}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
SOFT="$REPO/Software"
BIN="$SOFT/Apps/LVGL-GUI/simulator/build/bin"
DISP=:95
LOG=${SIM_LOG:-/tmp/x-training-sim.log}

[ -x "$BIN/HybridXTrainingSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }

# Today, as the simulator will see it (it uses the host's clock and zone).
TODAY=$(date +%Y%m%d)
DOW=$(( $(date +%u) - 1 ))            # 0 Monday .. 6 Sunday
LONG=$(( (DOW + 5) % 7 ))             # today is two days after the long run: the first quality day
[ "$REVIEW" = 1 ] && LONG=$(( (DOW + 4) % 7 ))   # REVIEW=1: three days after it, the easy run
DAYS=0
for k in 0 2 3 5; do DAYS=$(( DAYS | (1 << ((LONG + k) % 7)) )); done
START=$(date -d "$(date +%F) -$DOW days -$(( WEEK * 7 )) days" +%Y%m%d)
WEEKS=$([ "$PLAN" = 2 ] && echo 12 || echo 10)

rm -rf "$SOFT/Output" "$SOFT/SharedData"
mkdir -p "$SOFT/Output"
bool() { [ $(( (DAYS >> $1) & 1 )) = 1 ] && echo true || echo false; }
cat > "$SOFT/Output/app_config.json" <<EOF
{"schema":1,"values":{"plan":$PLAN,"fiveK":"22:00","fiveKRecent":true,"halfTime":"","raceDate":"","level":2,
"runMon":$(bool 0),"runTue":$(bool 1),"runWed":$(bool 2),"runThu":$(bool 3),"runFri":$(bool 4),"runSat":$(bool 5),
"runSun":$(bool 6),"longRunDay":$(( LONG + 1 )),"easyByHr":false}}
EOF
# "st": the days before today are settled (the pretend plan began weeks ago with nothing logged; the
# plan's memory, TP5, would log them missed and repeat the weeks).
printf '{"v":1,"s":[%d,2,%d,%d,0,0,0,1320,%s,1,0,0],"c":[0,%s,0,%d],"log":[],"st":%s}' \
    "$PLAN" "$DAYS" "$LONG" "$START" "$START" "$WEEKS" "$TODAY" > "$SOFT/Output/plan.json"
echo "--- pretend watch: today $TODAY (weekday $DOW), long run day $LONG, days mask $DAYS, plan from $START"

if [ "${REPS_BY_DISTANCE:-0}" = 1 ]; then
    printf '{"reps_by_distance":true}' > "$SOFT/Output/settings.json"
fi

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
sleep 2
cd "$BIN"
DISPLAY=$DISP stdbuf -oL -eL ./HybridXTrainingSimulator > "$LOG" 2>&1 & SIMPID=$!
cleanup() { kill -9 $SIMPID 2>/dev/null; kill $XPID 2>/dev/null; }
trap cleanup EXIT
for _ in $(seq 60); do
    grep -q "Mock.Buzzer::play" "$LOG" && break   # RunLVGL's first-fix buzz
    sleep 1
done
sleep 2
WID=$(DISPLAY=$DISP xdotool search --name 'X Training' | head -1)
[ -n "$WID" ] || { echo "FATAL: no simulator window" >&2; exit 1; }
key()  { DISPLAY=$DISP xdotool key "$1"; sleep "${2:-1}"; }
hold() { DISPLAY=$DISP xdotool keydown "$1"; sleep "$2"; DISPLAY=$DISP xdotool keyup "$1"; sleep 1; }
snap() { [ -n "$SHOTS" ] && mkdir -p "$SHOTS" && DISPLAY=$DISP timeout 10 import -window "$WID" "$SHOTS/$1.png" 2>/dev/null; return 0; }

echo "--- the plan, as the service read it"
grep -E "Plan settings|New plan|Paces s/km|Today:" "$LOG" | sed 's/^ *//'
if [ "${TREADMILL:-0}" = 1 ]; then
    key 2; key 2                          # L2 twice: Today -> Free run -> the Treadmill switch
    key 3                                 # R1: on
    snap 01a-treadmill-on
    key 1; key 1                          # L1 twice: back to Today
fi
TP="$REPO/build-tests/today_print"
TODAYF="$SOFT/SharedData/HybridX/training_today.json"
# TP6: the glance's file, written as the app opened, read back with the core's own reader.
today_check() {
    if [ -x "$TP" ]; then
        local out
        if out=$("$TP" "$TODAYF" "$TODAY" --expect "$1"); then echo "PASS training_today.json: the glance shows $1"
        else echo "FAIL training_today.json: expected the glance to show $1"; TODAY_FAILED=1; fi
        echo "$out" | sed 's/^/  /' | grep -E "^  (plan|on )"
    else
        echo "(build-tests/today_print is not built: the glance's file is not checked)"
    fi
}
TODAY_FAILED=0
echo "--- training_today.json after the app opened"
today_check Session
snap 01-start                             # Today, with today's session under it (TP3)
key 3 1                                   # R1: Today -> today's page
snap 01b-today
key 3 1                                   # R1: start it -> Treadmill or GPS run? (0f3c220)
snap 01b-mode
key 3 1                                   # R1: yes -> the countdown
snap 02-countdown
sleep 6                                   # the countdown runs out; the session starts
snap 03-first-step
grep -E "Planned session started" "$LOG" | sed 's/^ *//'
STEPS=$(grep -oE "Planned session started: .*, ([0-9]+) steps" "$LOG" | grep -oE "[0-9]+ steps" | grep -oE "[0-9]+")
RUNS=0
# Step through: each step runs a few seconds, then R2 ends it, until the workout ends.
if [ "${AUTO:-0}" = 1 ]; then
    # A distance-ended step is left to end by itself (the engine, on the assumed belt speed); any other is
    # skipped with the lap button after 5 s. A step that does not end in 400 s is pressed on.
    for i in $(seq 1 200); do
        line=$(grep "Treadmill step" "$LOG" | tail -1)
        n=$(grep -c "Treadmill step" "$LOG")
        if echo "$line" | grep -q "ends by distance"; then
            for _ in $(seq 400); do
                sleep 1
                [ "$(grep -c 'Treadmill step' "$LOG")" -gt "$n" ] && break
                grep -q "Workout completed" "$LOG" && break
            done
            [ "$(grep -c 'Treadmill step' "$LOG")" -gt "$n" ] || grep -q "Workout completed" "$LOG" || key 4 1
        else
            sleep "${AUTO_SKIP_SECS:-5}"
            key 4 1
        fi
        [ "$i" = 3 ] && snap 04-a-step
        RUNS=$i
        grep -q "Workout completed" "$LOG" && break
    done
else
for i in $(seq 1 60); do
    sleep "$STEP_SECS"
    [ "$i" = 2 ] && snap 04-a-step
    key 4 1                               # R2: the next step
    RUNS=$i
    grep -q "Workout completed" "$LOG" && break   # the service, after the last step
done
fi
echo "--- $RUNS steps ended with R2 (the program has $STEPS steps, repeats included in the run)"
sleep 2
snap 05-completed                         # "Workout completed", which dismisses itself
sleep 8
snap 05b-after-steps
key 3 1                                   # R1: action menu (pauses)
snap 06-menu
key 2; key 2                              # L2 twice: Save (Resume, End workout or Summary, Save)
snap 06b-menu-save
hold 3 3                                  # hold R1: save
if [ "${TREADMILL:-0}" = 1 ]; then
    snap 07-saved                         # the Saved screen with the plan's lines (recorded as the run stopped)
    sleep 6                               # then the distance screen
elif [ "$REVIEW" = 1 ]; then
    sleep 3
    snap 07-saved                         # Saved, with how it went (three lines)
    sleep 4                               # then the Feel screen
    snap 07d-feel
    case "$FEEL" in
        fresh) key 1 0.5; key 1 0.5; key 3 2 ;;     # Steady is selected: L1 twice, R1
        good)  key 1 0.5; key 3 2 ;;
        steady) key 3 2 ;;
        tired) key 2 0.5; key 3 2 ;;
        spent) key 2 0.5; key 2 0.5; key 3 2 ;;
        *)     key 4 2 ;;                           # skip: R2
    esac
    snap 07e-summary
    for _ in 1 2 3 4 5 6 7; do key 2 0.4; done      # the summary's faces: the seventh is How it went
    snap 08-how-it-went
else
    sleep 3
    snap 07-saved
fi
if [ "${TREADMILL:-0}" = 1 ]; then
    snap 07a-distance
    if [ "${TREAD_SKIP:-0}" = 1 ]; then
        key 4 2                           # R2: the run's own total stands
    else
        for _ in $(seq "${TREAD_TENTHS:-2}"); do key 2 0.3; done
        snap 07b-distance-tenths
        key 3                             # R1: on to the hundredths
        for _ in $(seq "${TREAD_FINE:-3}"); do key 2 0.3; done
        key 3 2                           # R1: save
    fi
    snap 07c-summary
fi
sleep 2

echo "--- after the run (service log)"
grep -E "Planned session|Today:|Workout|plan.json|Track stopped|activity" "$LOG" | sed 's/^ *//' | tail -n 20
# A session counts once it has run half its planned time (PlanState.hpp judgeSession); stepping
# through with R2 in seconds does not, and then the file rightly still says to do it. sim_trial.sh
# runs a whole one.
if grep -q '"log":\[\[' "$SOFT/Output/plan.json"; then WANT=Done; else WANT=Session; fi
echo "--- training_today.json after the save: the glance should show $WANT"
today_check $WANT
echo "--- plan.json"
cat "$SOFT/Output/plan.json"; echo
if [ "$REVIEW" = 1 ]; then
    echo "--- reviews.json (TP8)"
    cat "$SOFT/Output/reviews.json"; echo
    case "$FEEL" in fresh) FN=Fresh;; good) FN=Good;; steady) FN=Steady;; tired) FN=Tired;; spent) FN=Spent;; *) FN=none;; esac
    "$REPO/build-tests/review_print" "$SOFT/Output/reviews.json" --expect-count 1 --expect-newest judged \
        --expect-dir fast --expect-feel "$FN" --expect-off-run 1 || TODAY_FAILED=1
fi
echo "--- shared files"
find "$SOFT/SharedData" -type f 2>/dev/null | sort
echo "--- the FIT file"
FIT=$(find "$SOFT/Output" -name "*.fit" | head -1)
if [ -n "$FIT" ] && [ "${TREADMILL:-0}" = 1 ]; then
    # The metres the service was given at the distance screen (0 = skipped), from its own log line.
    ENTERED=$(grep -oE "Treadmill run saved: .* entered [0-9]+ m" "$LOG" | grep -oE "entered [0-9]+ m" | grep -oE "[0-9]+" | tail -1)
    ENTERED=${ENTERED:-0}
    echo "--- the treadmill's distance: entered $ENTERED m (0 = skipped)"
    python3 "$REPO/docs/experiments/fit_treadmill_plan_report.py" "$FIT" --log "$LOG" --entered "$ENTERED" \
        --link "$SOFT/SharedData/HybridX/act_training.json"
elif [ -n "$FIT" ]; then
    python3 "$REPO/docs/experiments/fit_plan_report.py" "$FIT"
    # TP4: the activity link (act_training.json, for HybridX Streak) holds this session: the
    # .fit's start and timer, sport 1 (run), and the training load from the .fit's records
    # (Edwards' TRIMP in the watch's default zones, as hybridx-link's family_check.sh works it out).
    echo "--- the activity link"
    python3 - "$SOFT/SharedData/HybridX/act_training.json" "$FIT" <<'PY'
import json, sys
import fitdecode
path, fit = sys.argv[1], sys.argv[2]
try:
    doc = json.load(open(path))
except (OSError, ValueError) as e:
    print(f"FAIL act_training.json: {e}"); sys.exit(1)
with fitdecode.FitReader(fit) as r:
    frames = [f for f in r if isinstance(f, fitdecode.FitDataMessage)]
sess = next(f for f in frames if f.name == "session")
start, timer = int(sess.get_value("start_time").timestamp()), sess.get_value("total_timer_time")
TH = [95, 114, 133, 152, 171, 190]
secs = [0] * 6
for f in frames:
    if f.name == "record" and f.has_field("heart_rate"):
        hr = f.get_value("heart_rate")
        secs[min(5, sum(1 for t in TH if hr and hr > t))] += 1
want = (sum(k * secs[k] for k in range(1, 6)) + 30) // 60
a = doc.get("a", [])
e = a[-1] if a else []
checks = [
    ("app", doc.get("v") == 1 and doc.get("app") == "HybridXTraining", doc.get("app")),
    ("one entry", len(a) == 1, f"{len(a)} entries"),
    ("start = the .fit's", bool(e) and e[0] == start, f"{e[0] if e else None} vs {start}"),
    ("timer = the .fit's", bool(e) and abs(e[2] - timer) <= 1, f"{e[2] if e else None} s vs {timer:.0f} s"),
    ("sport run", bool(e) and e[6] == 1, e[6] if e else None),
    ("load", len(e) > 7 and abs(e[7] - want) <= max(1, want * 0.05), f"{e[7] if len(e) > 7 else None} vs {want}"),
]
for name, ok, detail in checks:
    print(f"{'PASS' if ok else 'FAIL'} {name}: {detail}")
sys.exit(0 if all(c[1] for c in checks) else 1)
PY
else
    echo "no .fit written"
fi
[ "${TODAY_FAILED:-0}" = 0 ] || exit 1
