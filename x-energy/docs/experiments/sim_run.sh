#!/bin/bash
#
# X Energy's service in the simulator, live (x-energy/docs/NOTES.md, "SL2"): an empty watch
# records real minutes through the real Tracker and files, is stopped as the kernel stops it, and
# starts again. The simulator has no accelerometer: Software/Output/sim_motion sets the arm
# ("moving", "still" or "off"; the service makes the angles up). Checks:
#   - events.csv: start 1, first_minute, stop, start 2;
#   - the second start reloads the open minutes from the ring;
#   - the ring holds one record a minute, every minute of both runs, no repeats;
#   - Energy carries on across the restart (no jump back to the start value);
#   - the state file is there and readable (energy_replay --data reads the ring and the zones);
#   - energy_now.json, the family's file (SL3), is there, reads as version 1, and its minute, Energy
#     and state are the ring's at that minute, written within the last few minutes of the run.
# Build first: the simulator and build-tests' energy_replay. Needs Xvfb. About 5 minutes.
# Usage:  ./sim_run.sh [work-dir]   (FIRST=200 SECOND=130 the runs' seconds)
set -u

APP=$(cd "$(dirname "$0")/../.." && pwd)   # x-energy/
BIN="$APP/Software/Apps/LVGL-GUI/simulator/build/bin"
OUTPUT="$APP/Software/Output"
SHARED="$APP/Software/SharedData/HybridX"   # the app folder's ../SharedData/HybridX
WORK=${1:-$(mktemp -d)}
DISP=:${DISP:-93}
mkdir -p "$WORK"
FAIL=0

[ -x "$BIN/XEnergySimulator" ] || { echo "Build the simulator first ($BIN)" >&2; exit 1; }
[ -x "$APP/build-tests/energy_replay" ] || { echo "Build the host tools first (build-tests)" >&2; exit 1; }

Xvfb $DISP -screen 0 800x800x24 >/dev/null 2>&1 & XPID=$!
SIMPID=
trap 'kill $XPID $SIMPID 2>/dev/null' EXIT
sleep 2

run() {   # run <seconds> <log>
    cd "$BIN"
    DISPLAY=$DISP ./XEnergySimulator > "$WORK/$2.log" 2>&1 & SIMPID=$!
    sleep "$1"
    kill $SIMPID 2>/dev/null; sleep 2; kill -9 $SIMPID 2>/dev/null; wait $SIMPID 2>/dev/null
}
pass() { echo "PASS  $1"; }
fail() { echo "FAIL  $1"; FAIL=1; }
expect() {   # expect <file> <pattern> <what>
    if grep -q -- "$2" "$1" 2>/dev/null; then pass "$3"; else fail "$3 (no \"$2\" in $1)"; fi
}

rm -rf "$OUTPUT" "$SHARED/energy_now.json"; mkdir -p "$OUTPUT"
echo moving > "$OUTPUT/sim_motion"
run "${FIRST:-200}" first
echo still > "$OUTPUT/sim_motion"
run "${SECOND:-130}" second

E="$OUTPUT/Data/events.csv"
expect "$E" ',start,1,' "the first start"
expect "$E" ',first_minute,' "the first minute"
expect "$E" ',stop,' "the stop"
expect "$E" ',start,2,' "the second start"
expect "$WORK/second.log" 'reloaded [1-9][0-9]* minutes from the ring' "the second start reloaded the span"
[ -f "$OUTPUT/Data/state.bin" ] && pass "state.bin written" || fail "no state.bin"

"$APP/build-tests/energy_replay" --data "$OUTPUT" --csv "$WORK/minutes.csv" > "$WORK/replay.md" 2>&1 \
    && pass "energy_replay reads the folder" || fail "energy_replay could not read the folder"
python3 - "$WORK/minutes.csv" "$SHARED/energy_now.json" <<'PY' || FAIL=1
import csv, json, sys
rows = {int(r["utc"]): r for r in csv.DictReader(open(sys.argv[1]))}
codes = ["unknown", "off", "asleep", "awake_night", "nap", "rest", "raised", "awake"]   # Minute.hpp labelCode
try:
    f = json.load(open(sys.argv[2]))
except Exception as e:
    print(f"FAIL  energy_now.json: {e}")
    sys.exit(1)
ok = True
def check(cond, what):
    global ok
    print(("PASS  " if cond else "FAIL  ") + what)
    ok = ok and cond
check(f.get("v") == 1, "energy_now.json is version 1")
check(360 <= f.get("need", 0) <= 600, f"it carries the sleep need ({f.get('need')} minutes; Hybrid Clock F5)")
r = rows.get(f.get("utc"))
check(r is not None, f"its minute ({f.get('utc')}) is in the ring")
if r is not None:
    last = max(rows)
    check(last - f["utc"] <= 10 * 60, f"written {(last - f['utc']) // 60} minutes before the last minute (at most 10)")
    check(abs(round(int(r["energy_x10"]) / 10) * 10 - f["e"]) <= 10,
          f"its Energy ({f['e'] / 10:.0f}) is the ring's at that minute ({int(r['energy_x10']) / 10:.1f})")
    check(codes[f["lab"]] == r["label"], f"its state ({codes[f['lab']]}) is the minute's label ({r['label']})")
print("      " + json.dumps(f))
sys.exit(0 if ok else 1)
PY
python3 - "$WORK/minutes.csv" "${FIRST:-200}" "${SECOND:-130}" <<'PY' || FAIL=1
import csv, sys
rows = list(csv.DictReader(open(sys.argv[1])))
utc = [int(r["utc"]) for r in rows]
energy = [int(r["energy_x10"]) for r in rows]
want = (int(sys.argv[2]) + int(sys.argv[3])) // 60 - 1
ok = True
def check(cond, what):
    global ok
    print(("PASS  " if cond else "FAIL  ") + what)
    ok = ok and cond
check(len(rows) >= want, f"{len(rows)} minutes in the ring (at least {want})")
check(all(b - a == 60 for a, b in zip(utc, utc[1:])), "one record a minute, none missing or repeated")
check(all(r["worn"] == "1" for r in rows), "every minute worn (the motion mock moves the arm)")
labels = [r["label"] for r in rows]
check("awake" in labels, "awake minutes while moving")
drops = [b - a for a, b in zip(energy, energy[1:])]
check(all(-3 <= d <= 3 for d in drops), f"Energy carries on, a minute at a time (steps {sorted(set(drops))} tenths)")
print(f"      Energy {energy[0] / 10:.1f} to {energy[-1] / 10:.1f} over {len(rows)} minutes; labels {sorted(set(labels))}")
sys.exit(0 if ok else 1)
PY
[ $FAIL -eq 0 ] && echo "ALL PASS" || echo "SOME FAILED"
exit $FAIL
