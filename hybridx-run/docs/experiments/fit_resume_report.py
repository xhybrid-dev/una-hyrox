#!/usr/bin/env python3
"""Check a HybridX Run FIT file that went through Resume later.

Prints the records, the breaks between them (a pause shows as a gap in the record
timestamps and a stop_all/start event pair), laps, and the session's totals, and
checks the file is sound (CRC) and the distance never goes backwards.

Usage:  python3 fit_resume_report.py <file.fit>     Needs: pip install fitdecode
"""
import sys

import fitdecode


def main(path):
    recs, events, laps, session = [], [], [], None
    with fitdecode.FitReader(path, check_crc=fitdecode.CrcCheck.RAISE) as fit:
        for f in fit:
            if not isinstance(f, fitdecode.FitDataMessage):
                continue
            if f.name == "record":
                recs.append(f)
            elif f.name == "event":
                events.append((f.get_value("timestamp"), f.get_value("event_type")))
            elif f.name == "lap":
                laps.append(f)
            elif f.name == "session":
                session = f
    print(f"== {path}")
    print(f"  records: {len(recs)}  laps: {len(laps)}  events: {[e[1] for e in events]}")
    ok = True
    gaps = []
    for a, b in zip(recs, recs[1:]):
        d = (b.get_value("timestamp") - a.get_value("timestamp")).total_seconds()
        if d > 5:
            gaps.append((a.get_value("timestamp"), d))
    for t, d in gaps:
        print(f"  break after {t}: {d:.0f} s with no records")
    dists = [r.get_value("distance") for r in recs if r.has_field("distance") and r.get_value("distance") is not None]
    if any(b < a for a, b in zip(dists, dists[1:])):
        print("  FAIL: distance goes backwards")
        ok = False
    if session is not None:
        print(f"  session: timer {session.get_value('total_timer_time')} s, elapsed "
              f"{session.get_value('total_elapsed_time')} s, distance {session.get_value('total_distance')} m, "
              f"laps {session.get_value('num_laps')}")
    else:
        print("  FAIL: no session message")
        ok = False
    print("  OK" if ok else "  NOT OK")
    return ok


if __name__ == "__main__":
    sys.exit(0 if main(sys.argv[1]) else 1)
