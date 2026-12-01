#!/usr/bin/env python3
"""Turns the Clock Probe's logs (the folder Apps/ClockProbe/Logs, copied back over USB) into the answers
to Gate F0's questions (x-clock/docs/NOTES.md).

    python3 x-clock/docs/experiments/probe_report.py <Logs dir> [--md report.md]

It reads events.csv, min_*.csv, days.csv, scan_*.txt and state.txt, and says for each question what the
log shows, or that it cannot tell from this log (and what to do about it).
"""
import csv
import datetime
import glob
import math
import os
import random
import re
import statistics
import sys
from collections import Counter, defaultdict


def rows(path):
    with open(path, newline="", encoding="utf-8", errors="replace") as f:
        return list(csv.DictReader(f))


def num(v):
    try:
        return int(v)
    except (TypeError, ValueError):
        return None


def utc_day(u, tz_minutes):
    return (datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=u + tz_minutes * 60)).strftime("%a %d")


def kv(detail):
    out = {}
    for part in detail.replace(";", " ").split():
        if "=" in part:
            k, v = part.split("=", 1)
            out[k] = v
    return out


def quiet_minutes(mins):
    """The minutes a battery comparison can use: the face in front all minute (10 or more GUI reports), no
    steps, not charging, a current reading, and a full minute since the row before. [(row, discharge mA)]."""
    out = []
    for a, b in zip(mins, mins[1:]):
        if int(b["utc"]) - int(a["utc"]) != 60 or num(b["charging"]) == 1:
            continue
        if (num(b["gui_reports"]) or 0) < 10:
            continue                                   # an app was in front: not a quiet minute
        if num(a["steps"]) is None or num(a["steps"]) != num(b["steps"]):
            continue                                   # you were moving
        c = num(b["ma_x100"])
        if c is None:
            continue
        out.append((b, -c / 100.0))
    return out


def bootstrap_diff(on, off):
    """on and off are [(hour key, mA)]. Mean on minus mean off, and its 95% interval resampled by hour.
    Returns (diff, low, high, hours on, hours off); low and high are None with too few hours."""
    def blocks(xs):
        d = defaultdict(list)
        for k, v in xs:
            d[k].append(v)
        return list(d.values())
    bon, boff = blocks(on), blocks(off)
    mean_of = lambda bl: statistics.mean([v for b in bl for v in b])
    d0 = mean_of(bon) - mean_of(boff)
    if len(bon) > 2 and len(boff) > 2:
        diffs = sorted(mean_of([random.choice(bon) for _ in bon]) - mean_of([random.choice(boff) for _ in boff])
                       for _ in range(3000))
        return d0, diffs[75], diffs[2925], len(bon), len(boff)
    return d0, None, None, len(bon), len(boff)


BURST = re.compile(r"kind=(\w+) n=(\d+) dropped=(\d+) peak=(-?\d+) s=(.*)")
LIT_X100 = 500   # a reading beyond 5 mA of discharge counts as lit (a quiet face draws 0.6 mA, a backlight 20 to 50)


def fisher_one_sided(a, n1, b, n2):
    """P(at least a of the a + b hits fall in group 1) when the hits are spread at random over n1 + n2 windows."""
    k, n = a + b, n1 + n2
    return sum(math.comb(n1, x) * math.comb(n2, k - x) for x in range(a, min(k, n1) + 1)) / math.comb(n, k)


def parse_burst(detail):
    """{"kind", "dropped", "samples": [(ms after the request, discharge mA)]} from a burst event, or None."""
    m = BURST.match(detail)
    if not m:
        return None
    samples = []
    for tok in m.group(5).split(";"):
        if "/" in tok:
            t, c = tok.split("/", 1)
            if num(t) is not None and num(c) is not None:
                samples.append((num(t), -num(c) / 100.0))
    return {"kind": m.group(1), "dropped": int(m.group(3)), "samples": samples}


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    md = None
    if "--md" in sys.argv:
        md = sys.argv[sys.argv.index("--md") + 1]
        args = [a for a in args if a != md]
    if not args:
        print(__doc__)
        return 2
    d = args[0]
    out = []
    p = out.append

    events = rows(os.path.join(d, "events.csv")) if os.path.exists(os.path.join(d, "events.csv")) else []
    mins = []
    for f in sorted(glob.glob(os.path.join(d, "min_*.csv"))):
        for r in rows(f):
            r["_day"] = os.path.basename(f)[4:12]
            mins.append(r)
    days = rows(os.path.join(d, "days.csv")) if os.path.exists(os.path.join(d, "days.csv")) else []
    scans = sorted(glob.glob(os.path.join(d, "scan_*.txt")))

    random.seed(1)
    tz = 0
    if mins:
        r0 = mins[0]
        lh, lm = int(r0["local"][:2]), int(r0["local"][3:5])
        uh = (int(r0["utc"]) // 3600) % 24
        um = (int(r0["utc"]) // 60) % 60
        tz = ((lh * 60 + lm) - (uh * 60 + um) + 720) % 1440 - 720   # local minus UTC, minutes
    p("# Clock Probe report")
    p("")
    p(f"Logs: `{d}`: {len(events)} events, {len(mins)} minute rows, {len(days)} day rows, {len(scans)} scan dumps.")
    p("")

    # ---- 1 and 3: did it run, and can a face write its own folder -------------------------------
    p("## 1 and 3. An LVGL face ran, and wrote its own folder")
    starts = [e for e in events if e["event"] == "start"]
    p(f"- {len(starts)} start(s) logged. " + ("The log exists, so a Clockface can write its own folder." if events else "No events.csv: either it could not write, or it never ran. Photograph the screen's 'Log write' row."))
    for e in starts[:3]:
        p(f"  - {e['detail']}")
    stops = Counter(e["detail"] for e in events if e["event"] == "stop")
    if stops:
        p("- how it stopped: " + ", ".join(f"{k} x{v}" for k, v in stops.items()))
    fails = sorted({e["detail"] for e in events if e["event"] == "connect_failed"})
    if fails:
        p("- sensors that would not connect: " + ", ".join(fails))
    p("")

    # ---- 2: the shared folder ---------------------------------------------------------------------
    p("## 2. The shared folder")
    sc = [e for e in events if e["event"] == "scan"]
    if sc:
        p(f"- {len(sc)} scans; the last: {sc[-1]['detail']}")
        why = Counter(e["detail"].split(":")[0] for e in sc)
        p("- triggers: " + ", ".join(f"{k} x{v}" for k, v in why.items()))
        changed = [e for e in sc if e["detail"].endswith("changed")]
        p(f"- {len(changed)} scan(s) saw something change (the full dump is in scan_*.txt)")
    if scans:
        last = open(scans[-1], encoding="utf-8", errors="replace").read().splitlines()
        # The newest dump (a file holds one or more '== scan' blocks).
        idx = max(i for i, l in enumerate(last) if l.startswith("== scan"))
        p(f"- the newest dump ({os.path.basename(scans[-1])}):")
        p("")
        for l in last[idx:]:
            if l.startswith(("== scan", "list ", "file ")) or l.startswith("  "):
                p("      " + l.rstrip())
        p("")
        p("  The lines under each `file` are the file's real content: the format the face will read.")
    else:
        p("- no scan dump: the probe could not write one, or never scanned.")
    p("")

    # ---- 4: the wrist ------------------------------------------------------------------------------
    p("## 4. Wrist raises, and the GUI's ticking")
    wr = [e for e in events if e["event"] == "wrist"]
    gs = [e for e in events if e["event"] == "gesture"]
    p(f"- {len(wr)} wrist event(s) logged, {len(gs)} gesture event(s).")
    if wr:
        us = [int(e["utc"]) for e in wr]
        per_day = Counter(utc_day(u, tz) for u in us)
        p("- per day: " + ", ".join(f"{k} {v}" for k, v in sorted(per_day.items())))
        gaps = [b - a for a, b in zip(us, us[1:]) if b - a < 10800]
        if gaps:
            g = sorted(gaps)
            p(f"- gap to the previous event: median {statistics.median(g):.0f} s, "
              f"{100*sum(1 for x in g if x > 60)//len(g)}% over a minute, {100*sum(1 for x in g if x > 300)//len(g)}% over five. "
              "They come in bursts, so anything driven by them needs a quiet period first.")
        night = [u for u in us if 0 <= (u + tz * 60) % 86400 // 3600 < 6]
        p(f"- {len(night)} of them between 00:00 and 06:00: it fires on arm movement in sleep, not only on a raise to look.")
    else:
        p("- none heard. If the mode was `on` that day and the wrist was raised, then a face does not get them: "
          "say so, and the face needs another way to wake.")
    p("- the GUI's resume and suspend lines are logged together when the face comes back (it gets no ticks while "
      "away, so its flags are handled on the first tick after): their order and timing are not reliable. The "
      "minute rows' tick reports are.")
    if mins:
        full = sum(1 for r in mins if (num(r["gui_reports"]) or 0) >= 10)
        none = sum(1 for r in mins if (num(r["gui_reports"]) or 0) == 0)
        p(f"- of {len(mins)} minutes: {full} had 10 or more tick reports (ticked the whole minute), {none} had none.")
        nt = [r for r in mins if 0 <= (num(r["local"][:2]) or 0) < 6]
        if nt:
            p(f"- between 00:00 and 06:00: {sum(1 for r in nt if (num(r['gui_reports']) or 0) >= 10)} of {len(nt)} minutes "
              "ticked the whole minute, so a dark screen does not stop the ticks.")
        fps = [num(r["gui_fps_x10"]) for r in mins if num(r["gui_fps_x10"])]
        if fps:
            p(f"- frame rate when ticked: median {statistics.median(fps)/10:.1f} a second (the watch's is 10).")
        # stretches with no ticks: another app was in front, or the watch was charging
        st_, i = [], 0
        while i < len(mins):
            if (num(mins[i]["gui_reports"]) or 0) == 0:
                j = i
                while j + 1 < len(mins) and (num(mins[j + 1]["gui_reports"]) or 0) == 0 and \
                        int(mins[j + 1]["utc"]) - int(mins[j]["utc"]) <= 120:
                    j += 1
                if j - i + 1 >= 3:
                    st_.append((mins[i], mins[j], j - i + 1))
                i = j + 1
            else:
                i += 1
        if st_:
            p("- stretches of 3 or more minutes with no ticks (another app in front, or charging; match them to what you did):")
            for a, z, k in st_:
                p(f"  - {a['_day']} {a['local']} to {z['local']}, {k} min")
    # gaps in the minute rows: the service was not running
    if mins:
        gp = [(mins[i], mins[i + 1]) for i in range(len(mins) - 1) if int(mins[i + 1]["utc"]) - int(mins[i]["utc"]) > 300]
        if gp:
            p("- gaps in the minute rows (the face's service was not running):")
            for a, z in gp:
                p(f"  - {a['_day']} {a['local']} to {z['_day']} {z['local']}, {(int(z['utc'])-int(a['utc']))//60} min")
    p("")

    # ---- 5: the cost of the wrist subscription ------------------------------------------------------
    p("## 5. What the wrist subscription costs")
    quiet = quiet_minutes(mins)
    sel = [(b["wrist_mode"], b["_day"] + b["local"][:2], cur) for b, cur in quiet]
    if sel:
        p("Quiet minutes only: the face in front all minute, no steps, not charging.")
        flat = {}
        for mode in ("on", "off"):
            xs = [x for x in sel if x[0] == mode]
            flat[mode] = xs
            if xs:
                v = [x[2] for x in xs]
                p(f"- wrist {mode}: {len(xs)} minutes, instantaneous discharge mean {statistics.mean(v):.2f} mA, median {statistics.median(v):.2f}")
        if flat["on"] and flat["off"]:
            d0, lo, hi, non, noff = bootstrap_diff([(k, v) for _, k, v in flat["on"]],
                                                   [(k, v) for _, k, v in flat["off"]])
            if lo is not None:
                p(f"- on minus off: {d0:+.2f} mA, 95% interval {lo:+.2f} to {hi:+.2f} mA "
                  f"(resampled by hour, {non} hours on, {noff} off). An interval holding 0 means no cost was seen.")
            else:
                p(f"- on minus off: {d0:+.2f} mA (too few hours for an interval).")
    else:
        p("- no quiet minutes with the gauge reading: leave it a few days, or pin a mode with mode.txt.")
    p("")
    p("The gauge's remaining-capacity counter (`mah_x10`) is shown per night for comparison, but it is not reliable "
      "as an absolute: after a flat-to-full charge it read 215 mAh at '100%' on a battery that read about 123 mAh "
      "full the day before, and it then fell by 3 mAh an hour for a day. Do not read a mode's cost from it unless "
      "both nights start under the same conditions.")
    nights = defaultdict(list)
    for r in mins:
        h = num(r["local"][:2])
        if h is not None and 1 <= h < 6 and num(r["charging"]) != 1 and num(r["mah_x10"]) is not None:
            nights[(r["_day"], r["wrist_mode"])].append(r)
    for (day, mode), rs in sorted(nights.items()):
        if len(rs) >= 120:
            mins_ = (int(rs[-1]["utc"]) - int(rs[0]["utc"])) / 60
            drop = (num(rs[0]["mah_x10"]) - num(rs[-1]["mah_x10"])) / 10.0
            p(f"- night of {day} (wrist {mode}), 01:00 to 06:00: counter fell {drop:.1f} mAh in {mins_:.0f} min = {drop/(mins_/60):.2f} mA")
    p("")

    # ---- 8: the history of activity ---------------------------------------------------------------
    p("## 8. The watch's own daily figures, for choosing none / low / high")
    if days:
        last_of = {}
        for r in days:
            last_of[r["date"]] = r
        p("| date | last hour | steps | active min | floors |")
        p("|---|---|---|---|---|")
        for k in sorted(last_of):
            r = last_of[k]
            p(f"| {k} | {r['hour']} | {r['steps'] or '?'} | {r['active_min'] or '?'} | {r['floors'] or '?'} |")
        p("")
        p("These are the last reading of each day (the day's total if the probe ran to its end). The family's "
          "training load per day is in the scan dump's `act_*` lines (the eighth number of each entry).")
    else:
        p("- no days.csv: the daily sensors did not connect, or the probe ran less than an hour.")
    p("")

    # ---- 9: the light on a raise (Gate F0b) -------------------------------------------------------
    p("## 9. The light on a raise (Gate F0b)")
    lights = [e for e in events if e["event"] == "light"]
    lmodes = [e for e in events if e["event"] == "light_mode"]
    burst_ev = [e for e in events if e["event"] == "burst"]
    burst_fail = [e for e in events if e["event"] == "burst_failed"]
    ymd = lambda u: (datetime.datetime(1970, 1, 1) + datetime.timedelta(seconds=u + tz * 60)).strftime("%Y%m%d")
    if not lights and not lmodes:
        p("- no light lines: this log is from the F0 build (0.1.0), or the light never ran.")
    else:
        if lmodes:
            p("- light.txt as read: " + "; ".join(sorted({e["detail"] for e in lmodes})))
        # what happened to each raise, a day at a time
        def outcome(detail):
            first = detail.split()[0] if detail.split() else "?"
            return first[len("skip="):] if first.startswith("skip=") else first
        per = defaultdict(Counter)
        bad_send = 0
        for e in lights:
            per[ymd(int(e["utc"]))][outcome(e["detail"])] += 1
            if e["detail"].startswith("sent") and "send_ok=0" in e["detail"]:
                bad_send += 1
        mode_of = {}
        for dkey in {r["_day"] for r in mins}:
            c = Counter(r.get("light_mode", "") for r in mins if r["_day"] == dkey)
            mode_of[dkey] = c.most_common(1)[0][0] or "?"
        cols = ["sent", "control", "quiet", "hidden", "debounce", "charging", "off", "noclock"]
        p("")
        p("| day | light | " + " | ".join(cols) + " |")
        p("|---|---|" + "---|" * len(cols))
        for dkey in sorted(per):
            p(f"| {dkey} | {mode_of.get(dkey, '?')} | " + " | ".join(str(per[dkey].get(c, 0)) for c in cols) + " |")
        p("")
        p("  *sent*: a request went to the kernel. *control*: a raise on a light-off day that would have been lit. "
          "The others are why a raise was left alone (*hidden*: another app was in front).")
        if bad_send:
            p(f"- **{bad_send} request(s) could not be sent** (`send_ok=0`): the kernel message could not be made or queued.")

        # the ten-second current windows
        wins = [w for w in (parse_burst(e["detail"]) for e in burst_ev) if w and w["samples"]]
        p("")
        p(f"- current windows: {len(wins)} with readings, {len(burst_fail)} could not start "
          "(`burst_failed`: the gauge would not report once a second).")
        if wins:
            distinct = [len({c for _, c in w["samples"]}) for w in wins]
            p(f"- **the gauge's reading is refreshed every few seconds, not every second**: a window of "
              f"{statistics.median([len(w['samples']) for w in wins]):.0f} samples held {statistics.mean(distinct):.1f} different "
              "readings on average. A window therefore sees about two fresh readings, and can miss a light of a few "
              "seconds altogether (a 3 s light against a refresh every 4 to 5 s should be caught about two times in three).")
            peaks = {}
            for kind, title in (("sent", "after a request"), ("control", "a raise with no request (control)")):
                pk = sorted(max(c for _, c in w["samples"]) for w in wins if w["kind"] == kind)
                peaks[kind] = pk
                if pk:
                    p(f"- {title}: {len(pk)} window(s); peak discharge median {pk[len(pk)//2]:.1f} mA, largest {pk[-1]:.1f} mA; "
                      + ", ".join(f"{sum(1 for x in pk if x >= t)} at {t} mA or more" for t in (10, 15, 20)) + ".")
            s15, c15 = [sum(1 for x in peaks.get(k, []) if x >= 15) for k in ("sent", "control")]
            ns, nc = len(peaks.get("sent", [])), len(peaks.get("control", []))
            if ns and nc:
                p(f"- at 15 mA or more: {s15} of {ns} after a request against {c15} of {nc} with none (one-sided Fisher "
                  f"exact p = {fisher_one_sided(s15, ns, c15, nc):.3f}). A lit backlight draws 20 to 50 mA (the SDK's "
                  "table); the baseline here is about 0.6 mA with spikes to 10 mA or more.")
                p("  **Read it with Jon's notes.** A small p says the requests were followed by a load that raises do not "
                  "make on their own. It does not say the screen lit every time: the gauge misses short loads (above).")
            p("  The cost of a light cannot be read from these windows (the readings are too sparse); the day-by-day "
              "comparison below is the better price.")
        elif lights and any(e["detail"].startswith("sent") for e in lights):
            p("- no current windows came back: only Jon's eyes and the minute rows can say what the light did.")

        # the battery over whole days: light on against light off, quiet minutes only
        if quiet and any("light_mode" in b for b, _ in quiet):
            on = [(b["_day"] + b["local"][:2], cur) for b, cur in quiet if b.get("light_mode") == "on"]
            off = [(b["_day"] + b["local"][:2], cur) for b, cur in quiet if b.get("light_mode") == "off"]
            p("")
            if on and off:
                d0, lo, hi, non, noff = bootstrap_diff(on, off)
                p(f"- quiet minutes, light on {len(on)} against off {len(off)}: on minus off {d0:+.2f} mA"
                  + (f", 95% interval {lo:+.2f} to {hi:+.2f} mA (by hour, {non} on, {noff} off)." if lo is not None
                     else " (too few hours for an interval)."))
                p("  An interval holding 0 means no whole-day cost shows in the quiet minutes. The light itself is on for "
                  "seconds, so its real cost is in the current windows above, not here.")
            else:
                p("- light-on and light-off quiet minutes are not both there yet: leave it a few days in `auto`.")
    p("")

    text = "\n".join(out)
    if md:
        open(md, "w", encoding="utf-8").write(text + "\n")
        print(f"wrote {md}")
    else:
        print(text)
    return 0


if __name__ == "__main__":
    sys.exit(main())
