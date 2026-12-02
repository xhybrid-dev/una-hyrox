#!/bin/bash
#
# Resume later in the PC simulator (NOTES, "Resume later"): run, pause, choose Resume later (the app
# closes and no .fit may exist), open the app again, answer Resume, let the run go on, and Save & End.
# The one .fit is then decoded: one file, records either side of the break, the break shown as a pause.
#
# As sim_run.sh: Xvfb, xdotool (keys 1..4 are L1, L2, R1, R2), ImageMagick's import. Build the
# simulator first.
#
# Usage:  UNA_SDK=/path/to/una-sdk ./sim_resume.sh [seconds-before] [seconds-after] [shots-dir]
#   DISCARD=1  answers Discard to the parked run instead of Resume (nothing may be left behind).
#   TWICE=1    parks the resumed run a second time, then resumes it again before saving.
#   TREADMILL=1 a treadmill run (cadence-derived speed and distance); after Save the distance screen is skipped.
set -u
BEFORE=${1:-60}
AFTER=${2:-30}
SHOTS=${3:-}
REPO=$(cd "$(dirname "$0")/../.." && pwd)
SOFT="$REPO/Software"
BIN="$SOFT/Apps/LVGL-GUI/simulator/build/bin"
DISP=:97
LOG1=/tmp/hybridx-run-resume-1.log
LOG2=/tmp/hybridx-run-resume-2.log
LOG3=/tmp/hybridx-run-resume-3.log

[ -x "$BIN/HybridXRunSimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
rm -rf "$SOFT/Output"
mkdir -p "$SOFT/Output"
printf '{"schema":1,"values":{"birthYear":1986,"birthMonth":5}}' > "$SOFT/Output/app_config.json"

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
sleep 2
trap 'kill -9 ${SIMPID:-0} 2>/dev/null; kill $XPID 2>/dev/null' EXIT
cd "$BIN"

start_sim() {   # $1 = log
    DISPLAY=$DISP stdbuf -oL -eL ./HybridXRunSimulator > "$1" 2>&1 & SIMPID=$!
    for _ in $(seq 60); do grep -q "Mock.Buzzer::play" "$1" && break; sleep 1; done
    sleep 2
    WID=$(DISPLAY=$DISP xdotool search --name 'HybridX Run' | head -1)
    [ -n "$WID" ] || { echo "FATAL: no simulator window" >&2; exit 1; }
}
key()  { DISPLAY=$DISP xdotool key "$1"; sleep "${2:-1}"; }
hold() { DISPLAY=$DISP xdotool keydown "$1"; sleep "$2"; DISPLAY=$DISP xdotool keyup "$1"; sleep 1; }
snap() { [ -n "$SHOTS" ] && mkdir -p "$SHOTS" && DISPLAY=$DISP timeout 10 import -window "$WID" "$SHOTS/$1.png" 2>/dev/null; return 0; }
alive() { kill -0 "$SIMPID" 2>/dev/null; }
fits()  { find "$SOFT/Output/Activity" -name '*.fit' 2>/dev/null | sort; }

ORIG=/tmp/hybridx-run-resume-orig.fit

park_now() {    # on the running face: R1 (menu, paused), L2 (Resume later), R1
    # The live .fit as it stands (flushed up to its last 30 s mark): the replay must write the same bytes.
    cp "$(fits | head -1)" "$ORIG" 2>/dev/null
    key 3 1
    snap "$1-menu"
    key 2 1                                   # Resume later is the second row of a plain run
    snap "$1-menu-later"
    key 3 3                                   # R1: park
}

echo "== life 1: run $BEFORE s, pause, Resume later"
start_sim "$LOG1"
if [ "${TREADMILL:-0}" = 1 ]; then
    key 2; key 3; key 1                       # the Treadmill switch on, back to Start
fi
snap 01-start
key 3 2                                       # R1: start
sleep "$BEFORE"
park_now 02
sleep 3
if alive; then echo "FAIL: the app did not close after Resume later"; exit 1; fi
echo "app closed: ok"
echo "fit files after the park: $(fits | wc -l) (must be 0)"
ls -la "$SOFT/Output/Journal" 2>/dev/null
grep -E "parked|Run parked|Resume later" "$LOG1" | sed 's/^ *//'

echo "== life 2: reopen"
start_sim "$LOG2"
sleep 3
snap 03-parked-prompt
grep -E "parked run|Replay|replay" "$LOG2" | sed 's/^ *//'
if [ "${DISCARD:-0}" = 1 ]; then
    key 2 1; snap 03b-discard-selected
    hold 3 4                                  # hold R1: discard the parked run
    sleep 2
    snap 04-after-discard
    echo "files after discard:"; ls -la "$SOFT/Output/Journal" 2>/dev/null; echo "fit files: $(fits | wc -l)"
    grep -E "discarded" "$LOG2" | sed 's/^ *//'
    exit 0
fi
key 3 1                                       # R1: Resume
snap 04-resuming
for _ in $(seq 60); do grep -q "the run is back" "$LOG2" && break; sleep 1; done
sleep 2
snap 05-back-paused                           # the paused menu
grep -E "Replay|replay|the run is back|LVGL pool" "$LOG2" | sed 's/^ *//' | tail -n 6

if [ "${TWICE:-0}" = 1 ]; then
    echo "== park it again"
    key 2 1; key 3 3
    sleep 3
    alive && { echo "FAIL: the app did not close the second time"; exit 1; }
    echo "fit files after the second park: $(fits | wc -l) (must be 0)"
    start_sim "$LOG3"; sleep 3
    key 3 1
    for _ in $(seq 60); do grep -q "the run is back" "$LOG3" && break; sleep 1; done
    sleep 2
    snap 05b-back-again
    LOG2=$LOG3
fi

key 3 1                                       # R1: Resume (the run goes on)
snap 06-running-again
sleep "$AFTER"
key 3 1                                       # action menu (pauses)
key 2; key 2; key 2                           # Resume later, Summary, Save & End
snap 07-save
hold 3 3                                      # hold R1: save
sleep 3
snap 08-saved
if [ "${TREADMILL:-0}" = 1 ]; then
    sleep 2; key 4 2                          # R2: keep the estimate on the distance screen
fi
echo "== saved"
echo "fit files: $(fits | wc -l) (must be 1)"
ls -la "$SOFT/Output/Journal" 2>/dev/null || echo "no journal left: ok"
fits | while read -r f; do python3 "$REPO/docs/experiments/fit_resume_report.py" "$f"; done
if [ -s "$ORIG" ] && [ "${TWICE:-0}" != 1 ]; then
    echo "== the replay against the live file it replaced"
    python3 "$REPO/docs/experiments/fit_prefix_compare.py" "$ORIG" "$(fits | head -1)"
fi
