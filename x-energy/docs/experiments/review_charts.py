#!/usr/bin/env python3
"""X Energy's SL1 review charts: one picture for each noon-to-noon day of the probe week.

    energy_replay <Logs dir> --csv minutes.csv
    python3 x-energy/docs/experiments/review_charts.py minutes.csv <out-dir>

Each picture runs from 12:00 to 12:00 the next day, so the night sits in the middle. Three
bands share the clock:
  - heart rate: good readings (trust 2 or more) as dots, others faint;
  - movement: the largest 5-second arm step each minute (degrees, capped at 30), with the
    5-degree still line;
  - Energy, 0 to 100.
Behind them, each minute's label: asleep, awake in the night, nap, rest, raised heart
rate at rest, off the wrist, or unknown (no data). Needs matplotlib.
"""

import csv
import os
import sys
from collections import defaultdict
from datetime import datetime, timedelta

import matplotlib

matplotlib.use("Agg")
import matplotlib.dates as mdates  # noqa: E402
import matplotlib.pyplot as plt  # noqa: E402
from matplotlib.patches import Patch  # noqa: E402

COLOURS = {
    "asleep": "#3b6fb6",
    "awake_night": "#a9c4e8",
    "nap": "#3a9a5b",
    "rest": "#c8c8c8",
    "raised": "#e39b39",
    "off": "#d65a5a",
    "unknown": "#f0f0f0",
}
NAMES = {
    "asleep": "asleep",
    "awake_night": "awake in the night",
    "nap": "nap",
    "rest": "rest",
    "raised": "raised HR at rest",
    "off": "off the wrist",
    "unknown": "no data",
}


def broken(points):
    """Points with a None between any two more than 2 minutes apart, so lines break at gaps."""
    out = []
    for p in points:
        if out and out[-1] is not None and (p[0] - out[-1][0]) > timedelta(minutes=2):
            out.append(None)
        out.append(p)
    xs = [p[0] if p else None for p in out]
    ys = [p[1] if p else float("nan") for p in out]
    # matplotlib needs a time for every point: reuse the next one's for the break.
    for i, x in enumerate(xs):
        if x is None:
            xs[i] = xs[i + 1]
    return xs, ys


def load(path):
    rows = []
    with open(path, newline="") as fh:
        for r in csv.DictReader(fh):
            r["t"] = datetime.strptime(r["local"], "%Y-%m-%dT%H:%M")
            rows.append(r)
    return rows


def shade(ax, rows):
    """Background spans for each run of a label (awake left clear)."""
    run_start, run_label, prev = None, None, None
    for r in rows + [None]:
        lab = r["label"] if r else None
        t = r["t"] if r else None
        gap = prev is not None and t is not None and (t - prev["t"]) > timedelta(minutes=2)
        if lab != run_label or gap or r is None:
            if run_label in COLOURS and run_start is not None:
                ax.axvspan(run_start, prev["t"] + timedelta(minutes=1), color=COLOURS[run_label], alpha=0.35, lw=0)
            run_start, run_label = (t, lab) if r else (None, None)
        prev = r if r else prev


def main():
    if len(sys.argv) != 3:
        sys.exit("usage: review_charts.py minutes.csv <out-dir>")
    rows = load(sys.argv[1])
    out = sys.argv[2]
    os.makedirs(out, exist_ok=True)
    by_day = defaultdict(list)
    for r in rows:
        start = (r["t"] - timedelta(hours=12)).date()   # noon to noon
        by_day[start].append(r)
    for day, rs in sorted(by_day.items()):
        t0 = datetime.combine(day, datetime.min.time()) + timedelta(hours=12)
        t1 = t0 + timedelta(hours=24)
        fig, (a1, a2, a3) = plt.subplots(3, 1, figsize=(12, 7), sharex=True,
                                         gridspec_kw={"height_ratios": [3, 2, 2]})
        for ax in (a1, a2, a3):
            shade(ax, rs)
            ax.set_xlim(t0, t1)
            ax.grid(axis="y", color="#e6e6e6", lw=0.6)
        good = [(r["t"], int(r["hr_good"])) for r in rs if r["hr_good"] not in ("", "0")]
        anyhr = [(r["t"], int(r["hr_any"])) for r in rs if r["hr_any"] not in ("", "0") and r["hr_good"] in ("", "0")]
        if anyhr:
            a1.scatter(*zip(*anyhr), s=2, color="#bbbbbb", label="heart rate, low trust")
        if good:
            a1.scatter(*zip(*good), s=2, color="#b02a2a", label="heart rate, trust 2+")
        a1.set_ylabel("bpm")
        a1.set_ylim(35, 180)
        steps = [(r["t"], min(int(r["max_step_x10"]) / 10.0, 30.0)) for r in rs if r["max_step_x10"]]
        if steps:
            a2.plot(*broken(steps), lw=0.6, color="#444444")
        a2.axhline(5, color="#3b6fb6", lw=0.8, ls="--")
        a2.set_ylabel("arm step, deg")
        a2.set_ylim(0, 31)
        energy = [(r["t"], int(r["energy_x10"]) / 10.0) for r in rs]
        a3.plot(*broken(energy), lw=1.6, color="#1f7a7a")
        a3.set_ylim(0, 100)
        a3.set_ylabel("Energy")
        a3.xaxis.set_major_formatter(mdates.DateFormatter("%H:%M"))
        a3.xaxis.set_major_locator(mdates.HourLocator(interval=2))
        legend = [Patch(color=COLOURS[k], alpha=0.5, label=NAMES[k]) for k in COLOURS]
        a1.legend(handles=legend, loc="upper left", ncol=4, fontsize=7, frameon=False)
        a1.set_title(f"{day:%a %d %b} 12:00 to {day + timedelta(days=1):%a %d %b} 12:00", fontsize=11, loc="left")
        fig.tight_layout()
        path = os.path.join(out, f"day-{day:%Y%m%d}.png")
        fig.savefig(path, dpi=85)
        plt.close(fig)
        print(path)


if __name__ == "__main__":
    main()
