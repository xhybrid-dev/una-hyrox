#!/usr/bin/env python3
"""X Training: what a planned session's .fit file holds (TP2).

    python3 fit_plan_report.py <file.fit>

Prints the workout and its steps (with each speed target as a pace band), the
laps with the workout step each belongs to, the session, and the developer
fields. Then checks what X Training promises of the file: the workout is there
with its targets, every lap belongs to a step, the session is a run, and none of
X Run's VO2max fields are declared (the UNA app makes a card of every developer
field). And the target pace (NOTES "Target pace in the FIT file"): `target_pace`
is declared, and each record's value is the middle of the band of the step its lap
belongs to (whole s/km), or none on a step without a pace target. Records within a
second of a lap's edges are not judged. Exits 1 if a check fails. Needs fitdecode
(pip install fitdecode).
"""

import sys

import fitdecode


def pace(mmps):
    if not mmps:
        return "-"
    s = round(1e6 / mmps)
    return f"{s // 60}:{s % 60:02d}"


def band_middle(lo_mmps, hi_mmps):
    """TargetPace.hpp's bandMiddleSecPerKm: the mean of the edges' paces, whole s/km, half up."""
    if not lo_mmps or not hi_mmps:
        return None
    slow_ms = 10**9 // lo_mmps
    fast_ms = 10**9 // hi_mmps
    v = (slow_ms + fast_ms + 1000) // 2000
    return v if v < 0xFFFF else None


def step_middle(s):
    if s.get("target_type") != "speed":
        return None
    lo = s.get("custom_target_speed_low") or s.get("custom_target_value_low")
    hi = s.get("custom_target_speed_high") or s.get("custom_target_value_high")
    to_mmps = lambda x: round(x * 1000) if isinstance(x, float) else x
    return band_middle(to_mmps(lo), to_mmps(hi))


def fmt_pace(sec):
    return "-" if sec is None else f"{sec // 60}:{sec % 60:02d}"


def main(path):
    workout, steps, laps, session, devfields, records = None, [], [], None, [], []
    with fitdecode.FitReader(path) as fit:
        for frame in fit:
            if not isinstance(frame, fitdecode.FitDataMessage):
                continue
            v = {f.name: f.value for f in frame.fields}
            if frame.name == "workout":
                workout = v
            elif frame.name == "workout_step":
                steps.append(v)
            elif frame.name == "lap":
                laps.append(v)
            elif frame.name == "session":
                session = v
            elif frame.name == "field_description":
                devfields.append(v.get("field_name"))
            elif frame.name == "record":
                records.append((v.get("timestamp"), v.get("target_pace")))

    problems = []
    print(f"workout: {workout.get('wkt_name') if workout else None!r}, "
          f"{workout.get('num_valid_steps') if workout else 0} steps, sport {workout.get('sport') if workout else None}")
    for s in steps:
        dur = s.get("duration_type")
        val = s.get("duration_value") if "duration_value" in s else s.get("duration_time") or s.get("duration_distance")
        tgt = s.get("target_type")
        band = ""
        if tgt == "speed":
            lo = s.get("custom_target_speed_low") or s.get("custom_target_value_low")
            hi = s.get("custom_target_speed_high") or s.get("custom_target_value_high")
            # fitdecode scales speed to m/s
            lo_mmps = lo * 1000 if isinstance(lo, float) else lo
            hi_mmps = hi * 1000 if isinstance(hi, float) else hi
            band = f" {pace(hi_mmps)}-{pace(lo_mmps)} /km"
        elif tgt == "heart_rate":
            band = f" zone {s.get('target_hr_zone') or s.get('target_value')}"
        print(f"  {s.get('message_index')}: {s.get('wkt_step_name')!r} {s.get('intensity')} {dur} {val} "
              f"target {tgt}{band}")
    if workout is None or not steps:
        problems.append("no workout in the file")
    if not any(s.get("target_type") == "speed" for s in steps):
        problems.append("no step has a speed target")

    print(f"laps: {len(laps)}")
    for i, lap in enumerate(laps):
        print(f"  {i + 1}: step {lap.get('wkt_step_index')}, {lap.get('total_timer_time')} s, "
              f"{lap.get('total_distance')} m, {lap.get('lap_trigger')}, {lap.get('intensity')}")
    unlinked = [i + 1 for i, lap in enumerate(laps) if lap.get("wkt_step_index") is None]
    if unlinked and unlinked != [len(laps)]:
        problems.append(f"laps not linked to a step: {unlinked}")

    if session is None:
        problems.append("no session")
    else:
        print(f"session: sport {session.get('sport')}, sub_sport {session.get('sub_sport')}, "
              f"{session.get('total_timer_time')} s, {session.get('total_distance')} m, "
              f"{session.get('num_laps')} laps")
        if session.get("sport") != "running":
            problems.append("the session is not a run")
    print(f"developer fields: {devfields}")
    if any(name and "vo2" in name.lower() for name in devfields):
        problems.append("X Run's VO2max developer fields are declared")

    # The target pace in every record.
    if "target_pace" not in devfields:
        problems.append("target_pace is not declared")
    else:
        by_index = {s.get("message_index"): s for s in steps}
        judged, wrong, shown = 0, [], {}
        for i, lap in enumerate(laps):
            start, end = lap.get("start_time"), lap.get("timestamp")
            step = by_index.get(lap.get("wkt_step_index"))
            if start is None or end is None or step is None:
                continue
            want = step_middle(step)
            for t, got in records:
                if t is None or (t - start).total_seconds() < 1 or (end - t).total_seconds() < 1:
                    continue
                judged += 1
                if got != want:
                    wrong.append((i + 1, t.strftime("%H:%M:%S"), got, want))
            shown[i + 1] = fmt_pace(want)
        values = sorted({p for _, p in records if p is not None})
        print(f"target_pace: {len(records)} records, {judged} judged inside laps; "
              f"values {[fmt_pace(p) for p in values]}; by lap {shown}")
        if judged == 0:
            problems.append("no record judged for target_pace")
        if wrong:
            problems.append(f"{len(wrong)} records' target_pace differs from their step's band middle, "
                            f"first {wrong[:3]}")

    if problems:
        print("PROBLEMS: " + "; ".join(problems))
        return 1
    print("OK: the workout with its targets, laps linked to steps, a running session, no VO2max fields, "
          "each record's target pace its step's")
    return 0


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(2)
    sys.exit(main(sys.argv[1]))
