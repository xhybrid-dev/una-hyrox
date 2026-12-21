# X Energy: notes

**Name (Jon, 24 November 2026): X Energy**, to sound more optimistic than X Sleep, Body
or Battery. The folder was `x-sleep/` for the desk study. The final watch name is still
open (at most 15 bytes); the Gate SL0 probe is **Energy Probe** (`docs/PROBE.md`).

**The app:** automatic sleep and nap tracking, plus an all-day energy score of the kind
Garmin calls Body Battery. It also covers rest, stress and exercise. It is independent of
the other apps, but it would read the family's training load and share its results.

This file is the **scoping desk study** (24 November 2026): what the UNA Watch lets an
app measure, which sleep and energy metrics can be worked out from that, how far each
can be trusted, and what must be tested on a watch before anything is built. Nothing
here has run on a watch yet.

## The idea (Jon, 24 November 2026)

"A combined sleep tracker and body battery measure, as with Garmin devices and others.
The sleep tracker needs to be automatic, ideally to sense sleep automatically, naps,
rest alongside tracking body stresses, anxiety and exercise."

## The short answer

1. **Automatic tracking is possible in principle.**
   - A service started with `APP_AUTOSTART` runs from boot with no screen. It keeps its
     sensor subscriptions while other apps are open (service-lifecycle.md §3.2, §4.1).
   - The SDK's Alarm example already runs this way.
   - Whether a service can **afford** to watch you all night and day is the first
     unknown: the battery cost has never been measured. That is Gate SL0's first question.
2. **The core of sleep tracking works from motion and heart rate alone, by published
   methods.** Both are proven on Jon's watch in our apps.
   - What works: when you slept and woke, time asleep, wakings, restlessness, sleeping
     heart rate, regularity and sleep debt.
   - Naps and rest periods use the same detector, but are less certain.
3. **Garmin-style stress and sleep stages need beat-to-beat heart-rate variability
   (HRV).** This is the biggest open question.
   - The SDK lists a `HEART_BEAT` sensor ("beat peak event"), but gives it no parser,
     no simulator model and no example. Nobody, including us, has used it.
   - If it gives beat times, overnight HRV and a real stress score become possible.
   - If it doesn't, stress becomes a weaker proxy: a raised heart rate while you are
     still. Sleep stages should not be shown either way in a first version.
4. **An energy score (Garmin's Body Battery idea) can be built as our own open model.**
   - Sleep and rest charge it; activity and a raised heart rate at rest drain it.
   - It would use the family's own load score (Edwards' TRIMP).
   - Its numbers are ours to tune, not a validated measure.
   - "Body Battery" is Garmin's trademark, so it needs our own name.
5. **Anxiety cannot be measured from the wrist, and the app must not claim to.**
   - The honest version is a three-second self check-in on the watch, shown beside the
     measured numbers.
6. **Ask UNA first.**
   - Intervals was retired when UNA built structured workouts themselves
     (`hybridx-race/docs/NOTES.md` 5.25).
   - Nothing in the SDK hints at native sleep tracking: no sleep sensor type, no sleep
     FIT message, nothing in the docs. Even so, the same question should go to UNA
     before work starts, with the `HEART_BEAT`, SpO2 and power questions (see
     "Questions for UNA").

---

## Desk study: what the watch gives an app

Every claim cites the SDK at the pinned commit (`una-sdk/`, `sdk-v1.6.2`) or our own
notes.

### Running all night and all day

- **Autostart.** `APP_AUTOSTART On` starts the app's service at boot, "and only the
  service", with nothing on screen. It starts again on leaving USB mass storage
  (`Docs/service-lifecycle.md` §3.2).
  - The Alarm example is a Utility app built this way
    (`Docs/Examples/Alarm-Architecture.md`, "APP_AUTOSTART On").
  - `APP_TYPE` is one of Activity, Utility, Glance or Clockface (`Docs/sdk-setup.md:323`).
    This app would be a **Utility** with autostart.
- **What a resident service still gets.** Its sensor data arrives at the rate it asked
  for, "ungated". Other apps opening, the launcher, the glances screen and the screen
  timing out do not stop it (§4.1, §7).
- **Nothing wakes it on a timer.** The service waits for messages with a time limit
  (`getMessage(msg, kTickMs)`) and does its timed work when the wait runs out. It reads
  elapsed time from `sys.getTimeMs()` and never counts its own wake-ups (§4.2).
  - Asking for sensor data in batches (the `latency` argument of
    `SDK::Sensor::Connection`) should let it wake about once a minute. Whether batching
    saves power is for the probe.
- **Save as it goes.** A reboot, a firmware update's reboot, a watchdog reset or power
  loss give "no notice at all" (§7). Every few minutes of data must be written when it
  is made.
- **Not promised.** "That an idle service is never reclaimed", and "that a service
  exceeding its resource budget is left alone" (§1.1). A later kernel could limit
  full-time services, which is a store and future risk (Questions for UNA, 6).
- **Memory.** A resident service holds its RAM.
  - If later apps don't fit, "the launch fails". An already-running service is not
    removed to make room (§8).
  - So the logger must be small, and the probe must check that the family's largest
    apps (X Training, Race) still open while it runs.
- **It can take the screen.** An autostarted service can bring up its own screen
  (`REQUEST_APP_RUN_GUI`), as Alarm does to ring (§3.2). A smart alarm needs this.

### The sensors

The SDK's hardware diagram names the parts: a **PixArt PAH8316LS** optical heart-rate
sensor, a **BMI270** motion sensor and an **MS5837** barometer
(`Docs/development-workflow.md:435-437`). We found no public datasheet for the
PAH8316LS.

Status:
- **Proven** means one of our apps has read it on Jon's watch.
- **Documented** means the SDK gives a parser, but none of our apps has run it.
- **Unknown** means the SDK lists the type with no parser and no description of its data.

| Sensor (`SDK::Sensor::Type`) | Gives | Status | What it is for here |
|---|---|---|---|
| `HEART_RATE` (0x41) | bpm and a trust level 0-3 | **Proven** (Race, Run, Sauna, ...; Race's gate `bpm > 20 && trust 1-3`, Race NOTES:324) | Sleeping HR, rest, effort, energy |
| `HEART_RATE_EX` (0x43) | as above, plus the raw optical bpm, which is "0 when absent/stale/off-wrist" (`SensorDataParserHeartRateEx.hpp:33`) | **Proven** (Race) | Off-wrist detection |
| `HEART_RATE_METRICS_DAILY` (0x42) | the day's average and **resting** HR (`SensorTypes.hpp:41`) | Documented (the SDK's GlanceARHR example) | Resting HR without our own sums; also a sign the watch already samples HR all day |
| `HEART_BEAT` (0x40) | "Beat peak event" (`SensorTypes.hpp:39`) | **Unknown**: no parser (`Docs/SensorsLayer.md` table), no simulator model, used by no example and none of our apps | **The key to HRV**: beat times give the intervals between beats |
| `PPG` (0xF0) | "Photoplethysmogram data" | **Unknown**: no parser, no layout | Our own beat detection, if `HEART_BEAT` fails (heavy work) |
| `SPO2` (0xF1) | saturation % and trust | Documented, but whether this sensor has the red or infrared light SpO2 needs is not stated | Overnight oxygen trend |
| `ECG` (0x100) | "Electrocardiogram data" | Listed only; the hardware diagram shows no ECG part | Nothing |
| `ACCELEROMETER` / `FUSION_RAW` | 3 or 6 axes | **Proven** at 100 Hz during activities (RunLVGL, Workout; Velocity NOTES) | Arm angle and movement: the backbone of sleep detection |
| `MOTION_DETECT` (0xB0) | events: no motion, motion, significant motion | Documented | A cheaper motion signal than raw samples, if it is fine enough |
| `ACTIVITY_RECOGNITION` (0xC0) | still, walking, running, with confidence % | Documented | Rest versus moving about |
| `WRIST_MOTION` (0xA0) | wrist-raise events | **Proven** (Sauna's backlight) | A sign of being awake (looking at the watch) |
| `TOUCH_DETECT` (0x140) | "worn / unworn" (`SensorTypes.hpp:125`) | Documented | **Essential**: a watch on the bedside table is perfectly still and would score as deep sleep |
| `AMBIENT_TEMPERATURE` (0x70) | °C | **Proven** (Sauna): a temperature *inside* the watch with a long lag, which "settles near the skin under it plus a little" (Sauna NOTES:34, :654) | Overnight wrist-temperature change from your normal, where the lag does no harm |
| `STEP_COUNTER_DAILY`, `ACTIVITY_TIME_DAILY`, `FLOOR_COUNTER_DAILY` | today's steps, active minutes, floors | Documented (the SDK's GlanceSteps example) | Daytime activity context |
| `BATTERY_LEVEL`, `BATTERY_CHARGING` | % and on-charger | Documented | Not worn while charging; the probe's battery-drain measurement |

**Not in the SDK:**
- no breathing rate;
- no stress, sleep-state or HRV output;
- no history of past sensor readings that an app can read later.

The watch's own resting HR (above) is the only figure the watch keeps for the day.
Everything else an app wants about last night, it must have recorded itself while it
happened.

### Profile, clock and settings

- **The profile gives:**
  - height and weight (`RequestSystemSettings`, `CommandMessages.hpp:218-219`);
  - the watch's **heart-rate zone thresholds** (`ISettings::getHrThresholds()`), the
    same zones the family's training load uses (`hybridx-link/docs/ACTIVITY_LINK.md:67`);
  - daily goals.
- **It has no birth date, sex or time zone** (Weigh-in NOTES:55). Age-based figures
  would need phone settings, as Weigh-in and Run have.
- **Local time:** `time(nullptr)` is UTC; `localtime_r` gives local time in the zone *as
  it is now* (Streak NOTES E.5).
  - A night that crosses a time-zone change (travel, or the clocks going back) must be
    stored in UTC and shown in local time.

### Output, storage and sync

- **Haptics:** named effects and patterns (`IVibro.hpp`). The buzzer, and the Alarm
  pattern of waking the screen to ring.
- **The glance:** a 240 × 60 strip (`Docs/sdk-overview.md:66`), as Streak, Run,
  Training and Weigh-in already use.
- **Storage:**
  - the app's own folder;
  - `../SharedData/` for anything other apps should read (`Docs/shared-data.md`);
  - the family's `../SharedData/HybridX/`.
  - There is no free-space call (`IFileSystem.hpp`), and how much flash an app may use
    is not documented. X Velocity asked UNA the same question (Velocity NOTES, open
    question 5).
- **Sync:**
  - only activity FIT files reach the phone. The SDK's FIT profile has no sleep or
    monitoring messages (`Libs/Header/SDK/Fit/FitProfile.hpp`).
  - So, like X Weigh-in, **sleep data would stay on the watch**: no UNA app, no Garmin
    Connect, no Strava.

### The battery

- **What the documents say:**
  - The SDK's power diagram says a 400 mAh LiPo (`Docs/architecture-deep-dive.md:1713`).
    It is a generic diagram, so treat it as unverified.
  - A retailer's page (not UNA's) says about 10 days in everyday use and 20 hours with
    GPS.
- **What that implies:** if both are right, the whole watch averages about
  400 mAh / 240 h ≈ **1.7 mA**.
- **What an extra drain would cost**, on the same two assumptions:

  | Extra average current from this app | Days of everyday use |
  |---|---|
  | none | 10 (the retailer's figure) |
  | 0.25 mA | 8.7 |
  | 0.5 mA | 7.7 |
  | 1 mA | 6.2 |
  | 2 mA | 4.5 |

- **What we don't know:**
  - what the optical sensor costs at 1 reading a second, or whether a longer period
    dims it;
  - whether the watch already samples HR all day. It must sample something, since it
    reports a daily resting HR.
- **How the probe answers it:** it logs `BATTERY_LEVEL` through whole nights and days
  in each set-up.

---

## What can be measured, worked out, or neither

**How each metric is labelled:**

- **Kind**:
  - *Measured*: a sensor gives it.
  - *Worked out*: a published method applied to sensor data.
  - *Our model*: our own formula, with numbers for Jon to tune.
  - *Logged*: the wearer enters it.
- **Status**:
  - **Ready**: its inputs are proven on Jon's watch and the method is published.
  - **Likely**: an input is documented but unproven; the probe confirms it.
  - **Unknown**: it depends on `HEART_BEAT`, `PPG` or `SPO2`; only the probe or UNA can
    say.
  - **No**: no sensor for it, or not something a wrist can honestly measure.
- Everything automatic also depends on **Gate SL0's first answer**: a resident service
  that lasts all night at an acceptable battery cost.

### Sleep

| # | Metric (label on the watch) | Kind | How | Status | How far to trust it |
|---|---|---|---|---|---|
| 1 | **Bedtime and wake time** ("Asleep 23:20, up 06:45") | Worked out | Finds the night's sleep window from how little the arm's angle changes, with no diary: van Hees et al. 2018 (HDCZA), using 5-second arm angles from the accelerometer | Ready | Against lab sleep studies, a C-statistic of 0.86 (clinic patients) and 0.83 (good sleepers); tested against diaries in 3,752 people |
| 2 | **Time asleep**, **awake in the night**, **wakings**, **efficiency** | Worked out | Minute by minute: asleep when the arm's angle has not changed by more than 5° for 5 minutes (van Hees 2015; Cole-Kripke is the classic alternative); HR rising marks a waking | Ready | Wrist motion finds sleep well but misses lying awake still. For Cole-Kripke against a sleep lab: sensitivity 0.97, **specificity 0.33** (Marino 2013). HR should claw some of that back; how much is for the probe |
| 3 | Time to fall asleep | Logged, optional | Needs a "lights out" moment, which a wrist can't know. A "going to bed" press would give it | **No** automatically | |
| 4 | **Restlessness** | Worked out | Movement minutes within the window | Ready | Good: it is what the sensor measures directly |
| 5 | Sleep stages (light, deep, REM) | Worked out | Needs HRV as well as motion | **No** on motion and bpm alone; Unknown with beats | Even the best consumer devices (Oura, Fitbit, with HRV and years of tuning) reach a kappa of 0.45-0.70 against a sleep lab on four stages; cheap trackers below 0.33. **Recommendation: no stages in v1.** Show restless and settled periods instead |
| 6 | **Sleep debt** ("2 h 40 short this week") | Worked out | Time asleep against a target. Adults 18-60 need "7 or more hours" regularly (AASM and SRS consensus, Watson 2015). The wearer sets their own target | Ready | As good as #2 |
| 7 | **Regularity** (the Sleep Regularity Index; bedtime spread; weekday-to-weekend shift) | Worked out | SRI: the chance of being in the same state, asleep or awake, at two times 24 hours apart, 0-100 (Phillips 2017); from 7 nights | Ready | Robust: it uses timing, which actigraphy gets right |
| 8 | **Sleep score** (0-100) | Our model | From #2, #4, #6, #7 and sleeping HR | Ready (as a design) | Ours: the weights are Jon's, and the screen should say what drove it |
| 9 | **Smart alarm**: buzz at a restless moment in the 20 to 30 minutes before the alarm | Our model | Movement, plus the Alarm example's way of taking the screen | Likely | An extra. The evidence that it helps is thin |

### Naps and rest

| # | Metric | Kind | How | Status | How far to trust it |
|---|---|---|---|---|---|
| 10 | **Naps** ("Nap 14:10, 25 min") | Worked out | The same detector outside the night, counted only if HR drops towards sleeping levels; shortest nap is Jon's call | Ready (inputs) | **The weakest of the automatic sleep figures.** Lying on the sofa watching television looks like a nap to motion; the HR rule is what has to tell them apart. Expect false naps until tuned on real days |
| 11 | **Rest** (still, awake, HR near resting) | Worked out | Motion still, HR within your resting band, not asleep | Ready | Good as a description. It is what charges the energy score in the day |

### Heart and body

| # | Metric | Kind | How | Status | How far to trust it |
|---|---|---|---|---|---|
| 12 | **Resting HR** (the watch's own, today) | Measured | `HEART_RATE_METRICS_DAILY` | Likely | UNA's figure; how it is worked out is not documented |
| 13 | **Sleeping HR** (lowest, average, lowest 30 minutes) | Worked out | Trusted HR within the sleep window | Ready | Good: the wrist reads HR best when still. A 2-week normal makes "4 above your normal" meaningful |
| 14 | **Overnight HRV** (RMSSD) | Worked out | Intervals between beats from `HEART_BEAT` | **Unknown**: the biggest single question | If beats arrive, wrist optical RMSSD at night agrees well with a chest ECG (Polar Vantage V2: ICC 0.93). For WHOOP the error was close to the smallest meaningful change, so show **trends over days, not one night against the last** |
| 15 | Breathing rate | Worked out | From beat-to-beat intervals or raw PPG | Unknown, and hard | Not for v1 |
| 16 | Blood oxygen overnight | Measured | `SPO2` | Unknown | If it works: a trend only, never a breathing-disorder claim |
| 17 | **Wrist temperature change** ("+0.4° on your normal") | Worked out | Night's average of the watch's temperature against a 2-week normal | Likely | Proven to settle near skin temperature (Sauna). Overnight the lag doesn't matter. Its stability over a night is for the probe. Room temperature and bedding move it too |
| 18 | **Worn or not** | Measured | `TOUCH_DETECT`, the raw optical bpm 0 off the wrist, on charge | Likely | Essential, not shown: no figure counts minutes when the watch was off |
| 19 | Steps, active minutes, floors today | Measured | The `*_DAILY` sensors | Likely | UNA's own counts |

### Stress, anxiety and exercise

| # | Metric | Kind | How | Status | How far to trust it |
|---|---|---|---|---|---|
| 20 | **Exercise sessions and their load** | Measured (by the family) | Each X app's sessions and Edwards loads in `act_*.json`; fitness, fatigue and form in `streak_now.json` | Ready | Proven by the family check. Only our own apps' sessions, not UNA's built-in ones (`hybridx-link/docs/ACTIVITY_LINK.md`) |
| 21 | **Effort outside sessions** (stairs, walking, gardening) | Worked out | Minutes in the watch's HR zones, weighted 1 to 5 as the family's Edwards load is | Ready | As good as wrist HR on the move, which is weaker than at rest |
| 22 | Stress, Garmin-style (0-100 from HRV) | Worked out | Needs beats: Firstbeat's method, which Garmin uses, reads stress and recovery from 24-hour HRV | Unknown | The real thing, if `HEART_BEAT` works |
| 23 | **Raised heart rate at rest** ("HR up 18 while still, 40 min") | Our model | HR above your resting band while motion says still and you are not asleep | Ready | **Not "stress".** It cannot tell worry from coffee, heat, illness, a meal or alcohol. Label it for what it is |
| 24 | Anxiety | **No** | No wrist sensor measures anxiety; claiming to is a medical claim | **No** | |
| 24a | **How you feel** (a check-in: calm to very stressed, 1 to 5; optional tags such as caffeine, alcohol, late meal) | Logged | Three seconds on the watch, any time | Ready | Honest, and trackable. Shown beside #13, #17 and #23, it lets the wearer see their own patterns without the app claiming to detect them |

### Energy and readiness

| # | Metric | Kind | How | Status | How far to trust it |
|---|---|---|---|---|---|
| 25 | **Energy** (0-100 all day: our own Body Battery) | Our model | Charges during sleep and rest, faster the further HR sits below your normal (or by HRV, if beats work). Drains with effort (#20, #21 on the family's zone weights), with raised HR at rest (#23), and slowly while awake | Ready (inputs) | **Ours, and validated against nothing.** It can be made sensible and explainable, and compared with Jon's Garmin over the probe weeks, but it is not a measurement. Its constants are provisional, for Jon to tune, as Streak's form words were. **Needs its own name**: "Body Battery" is Garmin's trademark |
| 26 | **Readiness** (each morning) | Our model | Sleep against need (#2, #6), sleeping HR against normal (#13), form from Streak (#20), temperature change (#17), HRV if available (#14) | Ready | As #25. It fits the family: X Training could offer to ease a session after a short night (TP5 already makes offers) |
| 27 | **"Something's up"** | Our model | Sleeping HR and temperature both above normal for two nights or more | Likely | Information only: "your body is working harder than usual". Never "you are getting ill" |

**What v1 could honestly ship** (if Gate SL0 passes):
- #1, #2, #4, #6, #7, #8: automatic sleep;
- #10, #11: naps and rest, tuned on real days;
- #12, #13: resting and sleeping HR;
- #17, if the probe shows the temperature is steady overnight;
- #20, #21: exercise from the family, and effort outside it;
- #23: raised HR at rest;
- #24a: the check-in;
- #25, #26: energy and readiness.

If `HEART_BEAT` gives beat times, a v2 adds:
- #14, overnight HRV;
- #22, a true HRV stress score;
- HRV-based charging for #25.

---

## How it would work (outline, for discussion)

- **Three parts:** a resident logger (the service), the app's screens, and a glance.
- **The logger:**
  - A Utility with `APP_AUTOSTART On`, closing a **one-minute epoch** each minute.
  - Each epoch holds:
    - the arm-angle changes from 5-second mean angles;
    - a movement count;
    - HR minimum, mean, maximum and trusted seconds;
    - temperature;
    - flags: worn, on charge, in a recorded activity.
  - About 12 bytes a minute, so a day is 1,440 × 12 ≈ 17 KB.
  - Today's epochs stay in RAM and are appended to a day file every 10 minutes. A
    reboot then loses at most 10 minutes (service-lifecycle §7).
  - Fourteen days of minutes is about 242 KB. A night's summary is about 64 bytes, so a
    year of them is about 23 KB.
- **Working out the night:**
  - When the morning's sustained movement closes the window, the logger works out the
    night once.
  - It writes its own `nights.json`, and `../SharedData/HybridX/sleep_now.json` for the
    glance and the family.
- **Energy:** updated every minute from the epoch (cheap integer arithmetic) and stored
  with it.
- **The pure core:**
  - the window finder, minute scoring, naps, energy and readiness;
  - an injected clock, as the standing rules ask;
  - host-tested on the probe's recorded nights. As X Velocity's rule has it, **every
    recorded night becomes a test**.
- **Screens:**
  - Last night;
  - Energy now (with today's curve);
  - Trends (7 and 28 days: sleep, sleeping HR, regularity);
  - Check-in;
  - Settings.
- **Glance:** energy now and last night's sleep (for example "Energy 72 · slept 7h12").
- **Family:**
  - Streak could show readiness next to form;
  - X Training could take a short night into its offers;
  - the logger reads `act_*.json` to know which minutes were recorded sessions.
- **Fallback if a full-time service is not possible:** a "Sleep" activity the wearer
  starts at bedtime and stops on waking, recording like the SDK's HRMonitor example.
  - Still possible: bedtime, wake, time asleep, wakings, sleeping HR, regularity.
  - Lost: the automatic start, naps, all-day rest and the energy score.

## Risks

1. **Battery.** The whole idea rests on a cost the wearer accepts. The probe measures
   each set-up, from motion only to HR every second.
2. **The bedside table.** A watch taken off is perfectly still. Off-wrist detection
   (#18) must work, or every evening the watch is off counts as deep sleep.
3. **Awake but still** (reading in bed, television). Actigraphy's known weakness (#2).
   HR helps; the probe measures how much.
4. **Naps against sitting still.** The same problem in daylight (#10).
5. **Memory.** A resident logger could make the family's larger apps
   fail to open (service-lifecycle §8).
6. **The future kernel.** Full-time services are allowed but not promised
   (service-lifecycle §1.1). UNA might also restrict them in the store.
7. **No sync.** Sleep data never leaves the watch unless UNA adds a way, as with
   Weigh-in.
8. **Claims.**
   - It must stay a wellness app: no anxiety, sleep apnoea, heart-rhythm or illness
     claims.
   - Software that diagnoses can count as a medical device (in the UK, under the MHRA).
     Check the wording before the store listing.
9. **Names.** "Body Battery" (Garmin) cannot be used for the energy score.
10. **UNA builds it themselves.** The Intervals lesson.

## Gate SL0: the probe

**The build.**
- A small autostart Utility, `SleepProbe`, that logs a CSV line a minute:
  - motion (arm-angle change, movement count);
  - HR (min, mean, max, trusted seconds);
  - temperature;
  - the touch, motion and activity-recognition events;
  - battery % and charging.
- At the start of each night it also tries `HEART_BEAT`, `PPG` and `SPO2` for
  10 minutes each, logging every field it gets and the sensor's description text
  (`RequestGetDesc`).
- A phone setting chooses one of four set-ups:
  - **A**, motion only;
  - **B**, A plus HR every second;
  - **C**, A plus HR for one minute in every five;
  - **D**, B plus temperature and the event sensors.

**What it must answer:**

1. Does the service run all night and all day, through:
   - the screen going off;
   - other apps opening;
   - a run recorded in X Run;
   - USB?
2. What each set-up costs: battery % an hour, by night and by day.
3. **`HEART_BEAT`**:
   - Does it deliver anything, with what fields, how often, and with what timestamps?
   - Do the intervals agree with the HR?
4. `PPG`, `SPO2`, `ECG`: does anything arrive, and in what layout?
5. `TOUCH_DETECT`, `MOTION_DETECT`, `ACTIVITY_RECOGNITION`:
   - When do they fire?
   - Does touch say "not worn" on the bedside table?
6. `HEART_RATE_METRICS_DAILY`: when does resting HR change, and does it follow the night?
7. The temperature through a night.
8. With the probe running, do X Training and Race still open and record?
9. In set-up C, how long after reconnecting does the first trusted HR arrive?

**Jon's test:**
- **Seven nights**, the UNA on one wrist and his Garmin on the other.
- Include:
  - at least one nap;
  - an evening with the UNA off on the bedside table for an hour.
- Keep a short diary each day:
  - in bed, lights out, woke, out of bed;
  - naps;
  - caffeine and alcohol.
- Send:
  - the CSVs;
  - the Garmin's sleep, resting HR, HRV status and Body Battery for each day
    (screenshots or an export).
- These nights become the core's first tests.

## Proposed phases

| Phase | Work | Gate |
|---|---|---|
| **SL0** | Decisions; UNA asked; the probe built (CI) | Jon's seven nights; the answers above |
| SL1 | The pure core: window, minute scoring, naps, energy, readiness; host tests on the recorded nights, compared with the diary and the Garmin | Jon agrees the numbers and the energy model's shape |
| SL2 | The resident service (logger, files, the battery budget) and the screens | Two weeks on the wrist |
| SL3 | The glance and the family (`sleep_now.json`; Streak; X Training) | The family check extended |
| SL4 | HRV, stress and HRV-based charging, **only if `HEART_BEAT` delivers** | Against a chest strap overnight |
| SL5 | Store release (built 11 December 2026; "SL5" below) | Jon's week with the final build beside the store's X apps (WATCH_TEST "Gate SL5"); then the tag |
| SL6 | After 1.0.0 (proposed 20 December 2026; "SL6" below): reference nights, the sleep rules refined, an HRV consumer for UNA's new `RR_INTERVAL` | Jon agrees the plan; then the reference nights |

## Questions for Jon

1. **The name** on the watch, at most 15 bytes (X Energy, Jon's lead, 24 November), and a name
   for the energy score (not "Body Battery"). Some options: Energy, Charge, Reserve,
   Tank.
2. **The battery.** What cost is acceptable for automatic tracking? For example, 10 days
   down to 8 (about 0.25 mA, see "The battery").
3. **The fallback.** If a full-time service is too costly, is a start-at-bedtime Sleep
   activity worth having?
4. **The check-in** (#24a): yes, and which tags?
5. **Ground truth.**
   - Is the Garmin you compared X Run against still available for the probe nights?
   - Does it show sleep, HRV status and Body Battery?
   - Is there a chest strap for an HRV check later (Ride's probe used one)?
6. **UNA first?** Send the questions below before building the probe, or build the
   probe alongside?

## Questions for UNA

1. Are you building sleep tracking, all-day stress or an energy score into the watch?
2. `HEART_BEAT`:
   - Is it delivered on the watch?
   - What is its data layout?
   - Does it give beat times good enough for HRV during sleep?
3. `PPG`:
   - What is its layout and rate?
   - Which lights does the PAH8316LS have? Is `SPO2` real on this hardware?
4. Power:
   - What does optical HR cost at a 1-second period?
   - Does a longer period dim or duty-cycle the light?
   - Does the watch already sample HR all day (for its resting HR), and could an app
     read that history?
5. `TOUCH_DETECT`: is it the worn or unworn signal we should rely on?
6. Is a full-time `APP_AUTOSTART` service acceptable in the store, and will future
   kernels keep allowing it?
7. How much flash may an app use for logs?
8. Could the UNA app sync a non-activity file (a sleep log) to the phone?
9. `RR_INTERVAL` (0x44, on the SDK's `main` since 14 October 2026, not in a tag; "SL6" below):
   - When will the firmware produce it from a chest strap, and in which firmware?
   - Is the wrist sensor's version ("under evaluation") likely, and would it run at night?
   - Which SDK tag will first carry the type?
10. Heart rate floors at 40 bpm (Gate SL0): is that the watch's, and is the raw optical rate in
    `HEART_RATE_EX` floored too?

## Sources

- **Sleep window, no diary:** van Hees VT et al. (2018) *Sci Rep* 8:12975, "Estimating
  sleep parameters using an accelerometer without sleep diary"
  ([nature.com](https://www.nature.com/articles/s41598-018-31266-z)).
- **Sustained inactivity (5° for 5 minutes):** van Hees VT et al. (2015) *PLoS ONE*
  ([PMC4646630](https://pmc.ncbi.nlm.nih.gov/articles/PMC4646630/)).
- **Actigraphy against PSG (Cole-Kripke):** Marino M et al. (2013) *Sleep*
  ([PubMed 24179309](https://pubmed.ncbi.nlm.nih.gov/24179309/)).
  - Also: GT3X+ and Actiwatch ([PMC5779275](https://pmc.ncbi.nlm.nih.gov/articles/PMC5779275)).
- **Consumer sleep stages against PSG** (2024)
  ([PubMed 38087674](https://pubmed.ncbi.nlm.nih.gov/38087674/)).
- **Sleep duration:** AASM and SRS consensus, Watson NF et al. (2015)
  ([PMC4434546](https://pmc.ncbi.nlm.nih.gov/articles/PMC4434546/)).
- **Sleep Regularity Index:** Phillips AJK et al. (2017); its properties
  ([PubMed 33864369](https://pubmed.ncbi.nlm.nih.gov/33864369/)).
- **Wrist HRV at night against a chest ECG:**
  - Polar Vantage V2 against H10, Nuuttila et al.
    ([University of Jyväskylä](https://jyx.jyu.fi/bitstream/123456789/79291/1/nuuttilaym.pdf));
  - WHOOP, Bellenger et al. (2021)
    ([ACU](https://acuresearchbank.acu.edu.au/download/70f2691b687e5a4e0997266c34d00cec8a8d37a2d38cbc0f8233bfe57a4c56d9/950087/OA_Bellenger_2021_Wrist_based_photoplethysmography_assessment_of_heart.pdf)).
- **Stress and recovery from HRV (the method behind Garmin's):** Firstbeat white paper
  ([firstbeat.com](https://www.firstbeat.com/wp-content/uploads/2015/10/Stress-and-recovery_white-paper_20145.pdf)).
- **Body Battery™ (Garmin's trademark), and that it uses Firstbeat's analytics:**
  ([garmin.com](https://www.garmin.com/en-US/blog/?p=29612)).
- **Battery life claim (a retailer's page, not UNA's):**
  ([heyupnow.com](https://heyupnow.com/collections/brand-una-watch.oembed)).

---

## Gate SL0: the Energy Probe (24 November 2026)

Jon asked for an initial app that records every parameter above, to confirm the
viability of the full app, with the battery drain recorded and some nights set to record
nothing, as a baseline. He starts testing tonight. Jon's steps: `PROBE.md`.

### What it is

- **Energy Probe** (`Tools/Probe`):
  - app folder `EnergyProbe`, a Utility;
  - development APP_ID `939CAA3975888E07` (md5 of the folder name);
  - version 0.1.0;
  - started from the Bike Probe (`hybridx-ride/Tools/Probe`).
- **`APP_AUTOSTART On`**, as the SDK's Alarm example. The service starts at boot and
  after USB mode, and never exits because its screen closed. Only `COMMAND_APP_STOP` ends
  it, after writing the part-row and the state.
- **Five modes** (`Core/Header/ProbeMode.hpp`):
  - **Off**: the battery only, a row every 10 minutes (the baseline);
  - **Full**: every sensor below;
  - **Motion**: the accelerometer only;
  - **Heart**: `HEART_RATE_EX` every second only;
  - **Heart 1 in 5**: heart rate for the first minute of every five.
- **The nights:**
  - The night window defaults to 22:00–08:00, with presets 21–07, 23–09 and 00–10.
  - A night belongs to its evening's date.
  - The rotation runs from the first night seen: **Full, Off, Full, Off, Motion, Heart,
    Heart 1 in 5, Off**, then repeats.
  - The Tonight page overrides one night.
  - Days are Full (a setting makes them Off), so naps and rest are recorded.
- **Full connects:**
  - `ACCELEROMETER` at 100 ms with 1 s batches (`ACCELEROMETER_RAW` if that fails);
  - `HEART_RATE_EX` 1000/1000;
  - `HEART_BEAT` (0/1000);
  - `AMBIENT_TEMPERATURE`, `TOUCH_DETECT`, `MOTION_DETECT`, `ACTIVITY_RECOGNITION` and
    `WRIST_MOTION` (0/0);
  - `HEART_RATE_METRICS_DAILY`, `STEP_COUNTER_DAILY`, `ACTIVITY_TIME_DAILY` and
    `FLOOR_COUNTER_DAILY`;
  - in every mode, `BATTERY_LEVEL`, `BATTERY_CHARGING` and `BATTERY_METRICS` at 60 s
    (10 minutes when Off).
  - Periods and latencies are in ms, as the Bike Probe's and RunLVGL's watch-proven
    connections.
- **The sensor check** (on demand, 2 minutes):
  - asks for each of 21 types: `RequestDefault`, `RequestList` and `RequestGetDesc`;
  - connects those the logger doesn't already hold, and leaves the logger's own alone;
  - counts messages, samples and fields, and keeps the first three samples' first four
    fields as floats and hex;
  - this is where `HEART_BEAT`, `PPG`, `SPO2` and `ECG` get their first answer.

### The files (`Apps/EnergyProbe/Logs/`)

- **`min_<yyyymmdd>.csv`** (`MinuteEpoch`), 60 columns, integers only:
  - battery % ×100, charging and USB, mV, mA ×100, average mA ×100, mAh ×10;
  - wakes (messages a row);
  - motion: accelerometer samples, mean magnitude ×100 (to settle the unit), ENMO in
    mg ×10, **twelve 5-second arm angles** ×10 (van Hees), the angle change;
  - heart rate: samples, trusted samples (Race's gate), min, mean ×10, max, mean trust,
    optical-zero count, source, seconds to the first trusted reading;
  - the watch's daily AHR, RHR, steps, active time and floors;
  - temperature;
  - touch and its changes, motion-detect counts, activity class, wrist raises;
  - beats: count, RR mean, RMSSD ×10, rejected RR.
- **`nights.csv`** (`NightSummary`), a row per night:
  - battery at both ends, hours, **drain %/h ×100**;
  - the mAh drop and the mean current from it;
  - the fuel gauge's mean average current;
  - rows, worn minutes, heart-rate minutes;
  - flags: charged, restarted, partial, no battery, mode changed (Tonight changed while the night was on).
- **`events.csv`**, **`check_<utc>.csv`**, **`beats_<yyyymmdd>.csv`** (raw beats, first
  10 minutes of each hour) and **`state.txt`** (`StateFile`: the settings, the first
  night, the override, the open night's sums, the last 7 nights).
- **Writing:**
  - Rows are buffered and appended every 10 rows (open, seek to the end, write, close, as
    X Weigh-in's LogStore).
  - The state is written to `state.new`, then swapped in.

### Sizes

- The watch build (local compile check, not for a watch) is 214 KB.
- The service has 31 KB of code and 16 KB of data and bss, plus its 10 KB stack. That is
  what stays resident.

### Verified (here)

- **Host tests:** 39 (`Tests/Host`): schedule, rotation and override, civil dates, the
  minute row, the night's drain, the state file, fixed-point text.
- **Simulator:** rows written each minute; absent sensors listed in `events.csv`; the
  pages captured; R1 changes the override, window and daytime; the sensor check writes
  its file and lists 21 lines.
  - The GUI's queue holds ten messages, so the check lines go five to a message.
  - The simulator has no accelerometer, beat, temperature, touch, event or daily sensor,
    so they read as absent.
  - Closing the simulator's screen ends the program, so "logging continues with the
    screen closed" is for the watch to show.
  - **A night, end to end** (`docs/experiments/night_check.sh`, the local time moved with
    `TZ`):
    - the night opened at 22:00;
    - a restart at 07:58 the next morning carried it on (flagged restarted);
    - 08:00 closed it into `nights.csv`, the state's history and the Nights page.
  - Screens: `docs/screens/sl0-*.png` (`capture_screens.sh`, since SL2 `probe_screens.sh`).
- **`probe_report.py`:** run on the simulator's logs, and on a synthetic folder (four
  nights, one charged, a 10-hour night of angles). It found the made-up sleep window,
  23:00 to 06:55, and left out the charged night.
- **Local watch compile check** (Trail Quest's recipe).
- **CI**'s build is the one to install.

### What Gate SL0 must answer (Jon's eight nights)

1. Does the service log all night, every night, with no screen?
2. Each mode's drain against the Off nights (`probe_report.py`).
3. The sensor check: `HEART_BEAT`, `PPG`, `SPO2`, `TOUCH_DETECT` and the daily figures.
4. How the watch's temperature, touch and motion events behave overnight, and off the
   wrist on a bedside table.
5. Whether X Training and Race still open with the probe resident.
6. The first look at each night's sleep window and lowest heart rate, against Jon's
   Garmin and his notes.


### First run on the watch (Jon, 24 November 2026, before the first night)

Jon installed the CI build, opened it, ran the sensor check, then plugged the watch in to
copy the files.
- The files are those of a single ten-minute session (`min_20261124.csv`, 10 rows), plus
  `events.csv`, `check_1795523327.csv` and `state.txt`.
- `probe_report.py` reads them.

**The probe itself works on the watch:**
- **It autostarts.**
  - "start 1" came 21 s after boot.
  - After USB, it started again by itself ("start 2" at 456 s of uptime). It was stopped
    with `COMMAND_APP_STOP` when the cable went in.
- **It stays resident.** The screen was closed and reopened four times with no new start:
  the same service carried on.
- **The rows are complete.** Every minute has accelerometer data (600 samples, 10 Hz), heart
  rate, temperature, touch and the battery gauge.
- **The service wakes 120 to 300 times a minute in Full.**

**"Sensors failed: 0x10" is the beat sensor, and it is absent, not failing:**
- `HEART_BEAT` has no handle on the watch (the check: handle 0).
- Nor do `PPG`, `SPO2`, `ECG` and `GESTURE_RECOGNITION`.
- **So this watch gives no beat-to-beat timing, no raw PPG and no SpO2 through the SDK.**
- That settles the desk study's biggest question for now:
  - #14 (overnight HRV), #15 (breathing rate), #16 (SpO2) and #22 (HRV stress) are **No**
    unless UNA adds them;
  - stress stays the heart-rate proxy (#23);
  - the energy score charges on heart rate, not HRV.
- It goes to UNA as a question (Questions for UNA, 2-3).

**What the sensors are** (from their descriptions):
- **Accelerometer:** "BMI270 accelerometer", in **m/s²**. It reads 9.78 at rest, as the
  current SDK documents.
  - `ACCELEROMETER_RAW` sends three fields that do not read as floats. Its parser reads
    int16s; we do not use it.
- **Temperature:** "Barometer temperature", the MS5837's own sensor inside the watch. That
  fits X Sauna's finding of a lagging internal temperature near the skin.
  - It reads 30.2 °C, falling to 28.3 °C over ten minutes off the charger.
  - It arrives at 1 Hz.
- **Heart rate:** optical (source 1), trust about 2.7, 52 to 56 bpm at rest.
  - The first trusted reading came 27 s after connecting (18 s after the restart).
- **The watch's daily figures** arrive when connected, then only on a change:
  - AHR 56.0 and **RHR 41.0** bpm;
  - 1812 steps, 11 active minutes, 4 floors.
- **Touch, motion and wrist:**
  - Touch said "on the wrist" (1).
  - `MOTION_DETECT` events arrive.
  - `ACTIVITY_RECOGNITION` and `WRIST_MOTION` sent nothing in ten still minutes.
- **The battery gauge** (`BATTERY_METRICS`) reports, each minute:
  - volts;
  - the current and its average (negative is discharge);
  - **remaining capacity in mAh**.
- **Battery level** arrives only on a change. It stayed at 66.53 % for six minutes.

**The battery is about 132 mAh, not 400.**
- The gauge read 88.0 mAh at 66.53 %, and 92.5 mAh at 69.89 % after charging. Both give
  132 mAh for 100 %.
- So the SDK diagram's "400 mAh" (desk study, "The battery") is wrong for this watch.
- With the retailer's 10 days, the whole watch averages about **0.55 mA**, not 1.7.
- Revised "what an extra drain would cost":

  | Extra average current | Days of everyday use (132 mAh, 0.55 mA baseline) |
  |---|---|
  | none | 10 |
  | 0.25 mA | 6.9 |
  | 0.5 mA | 5.2 |
  | 1 mA | 3.5 |
  | 2 mA | 2.2 |

- With the screen on and the check running, the gauge's average current read 2 to 8 mA.
  That includes the screen, so it is not the probe's cost: the first night, screen off,
  gives that.
- But the margin is far tighter than the desk study assumed.
- The mAh reading (0.5 mAh steps or finer) measures the drain much more finely than the
  %, and the Off nights' baseline matters even more.

**For the next build** (not before the first nights: this one works):
- show absent sensors as "not on this watch" rather than "failed";
- log the gauge's design capacity once;
- stop asking for `HEART_BEAT` (and leave it to the check).

### Nights 1 and 2 (Jon's logs, 26 November 2026)

Jon sent the Logs folder after two nights:
- Tue 24, **Full**;
- Wed 25, **Off**;
- the days of the 25th and 26th, Full.

Read with `probe_report.py`; its sleep look now takes each night whole, across midnight.

**The logger:**
- every row of both nights is there;
- the Off night wrote a row every 10 minutes with the battery only, as designed;
- the night summaries, the rotation (Full, then Off) and the Nights page all worked.
- **One unexplained reset at 22:32 on the 24th**:
  - "start 11" came 10 s after a boot, with no `stop` before it, so the watch reset rather
    than closing the app (or Jon restarted it; to be asked).
  - The six rows in the RAM buffer (22:26 to 22:31) were lost, as designed.
  - The night carried on, flagged restarted.
- The afternoon of the 24th has three more boots with no stop (starts 5, 6 and 8): Jon
  installing and restarting.

**Night 1 (Full), from the rows** (`probe_report.py`; to be set against the Garmin and
Jon's notes):

| Hour | Heart rate (mean) | Arm still | ENMO, mg | Watch temp, °C |
|---|---|---|---|---|
| 22:00 | 50.0 | 33 % | 20 | 29.1 |
| 23:00 | 45.4 | 85 % | 8.7 | 32.8 |
| 00:00 | 44.4 | 90 % | 3.9 | 31.0 |
| 01:00-04:00 | 45 to 52 | 87 to 92 % | 3.5 to 4.4 | 28.9 to 30.3 |
| 05:00-07:00 | 44.7 to 46.0 | 78 to 90 % | 5.6 to 6.2 | 30.5 to 31.7 |
| 08:00 | 74.6 | 15 % | 59 | 26.1 |

- **Asleep about 22:59 to 07:59** (the crude window), 87 % still inside.
  - 07:59 is the end of the night window, so the true wake may be later; the 08:00 hour is
    plainly up and about.
  - The lowest 30 minutes of heart rate averaged **42.3 bpm**. The watch's own RHR is 41.0.
- **Heart rate touched exactly 40 bpm in 185 of 594 minutes.** 40 is the most common
  minute minimum by far, which looks like **a floor in the watch's heart rate**. Jon's
  Garmin's overnight low will tell.
- **The night and the day separate cleanly on every channel:**
  - heart rate: 44 to 52 at night, 57 to 85 by day;
  - arm still: 78 to 92 % at night, 2 to 22 % by day;
  - ENMO: 3.5 to 6 mg at night, 20 to 65 mg by day;
  - significant-motion events: 0 to 4 an hour at night, 50 to 450 by day;
  - activity-recognition events: about 0 at night, 10 to 250 by day;
  - the watch's temperature: 29 to 33 °C at night, 23 to 28 °C by day.
- `WRIST_MOTION` fired 2 to 22 times an hour at night: turning over, perhaps a
  restlessness signal.
- Touch stayed "on" all night. It flickered once during the evening's activity on the 25th.

**The battery, so far:**
- **Full costs about 0.85 to 0.95 mA, whole watch, day or night at rest.**
  - Night 1: 8.5 mAh in 10 h (0.70 %/h).
  - The morning of the 26th: 5 mAh in about 5.3 h.
- **The Off night is not a clean baseline yet.** It came after a hard evening (18:00 to
  20:00 on the 25th):
  - heart rate 101 to 124 and 14.7 °C, so outdoors, almost certainly with GPS;
  - 14 % gone in two hours, at 6 to 14 mA.
  - The gauge's remaining capacity then *rose* from 81.0 to 83.0 mAh in the first hours of
    the Off night (recovery after the load), before falling to 79.0 by 08:00.
  - So "2.0 mAh in 10 h (0.20 mA)" understates the baseline. The second half alone gives
    about 0.6 mA.
  - **Full's extra cost is somewhere between 0.2 and 0.65 mA** until a clean Off night pins
    it down. Jon is asked to keep the evening before an Off night free of long GPS
    sessions, or to note them.
- **The gauge is coarse:**
  - % moves in whole steps;
  - mAh moves in 0.5 steps and drifts after a heavy load.
  - So: whole nights only, never an hour.
- **The capacity, from % and mAh together:** 122 to 125 mAh on the 24th to 26th, 132 on
  the first run. "About 125 mAh" is the working figure; the design-capacity field, logged
  in the next build, will settle it.
- **What it means, provisionally:** with Full on all the time, the watch at rest draws about
  0.9 mA, which is about 5.8 days on a charge with no other use. GPS sessions come on top.
  The Motion and Heart nights will show which part costs what.

**Jon's answers (26 November 2026):**
1. **The 22:32 reset was an app update** Jon installed before bed, not a crash. So the
   probe has had no unexplained reset.
2. **The 25th's 18:00 to 20:00 session was an interval run in X Training** (GPS).
   - **X Training opened, recorded and saved with the probe resident.** That answers
     Gate SL0's memory question (5) for X Training; Race is still to try.
   - The probe logged straight through it, with the same optical heart rate, 101 to 124
     bpm.
3. **No Garmin on these nights.** For now the sleep windows are checked against Jon's own
   bed and wake times, not a second device. A night or two with the Garmin is still worth
   having before SL1 tunes anything.
4. **Friday's long run moves earlier in the day**, so Friday's Off night should give a
   cleaner baseline.

**For the next build** (after the week; nothing changes on Jon's watch mid-test):
- **A row filed under 1970:** `stop()` writes the part-row without setting the buffer's
  date. It happened once: `min_19700101.csv`, one row.
- **Worn minutes on an Off night:** they count the touch state carried over from the day,
  though touch is not connected. Clear it when the events group disconnects.
- **Absent sensors** as "not on this watch", not "failed"; and stop asking for
  `HEART_BEAT`.
- **The gauge's design capacity**, logged once.
- **Flushing more often** at night (5 rows), since a reset loses what is buffered.

---

## Gate SL0: the week (Jon's logs to 5 December 2026)

Eleven nights, 24 November to 4 December, every mode at least once:
- Full: 24, 26 November, 2 and 4 December;
- Off: 25, 27 November, 1 and 3 December;
- Motion: 28 November; Heart: 29; Heart 1 in 5: 30;
- every day Full.

About 13,800 minute rows. Read with `probe_report.py` and by hand (the scripts' figures
below).

### The logger: it works

- **Coverage:**
  - every night has all its rows: 600 for a recording mode, 60 when Off;
  - every recording minute has its sensors (accelerometer, heart rate, temperature,
    touch, gauge).
- **Uptime:** eleven days resident, through app updates, USB, charging and X Training
  sessions.
- **Resets:** none it caused. The one on the 24th was an app update.
- **Wakes a minute:** about 182 in Full, 61 in Motion or Heart, 13 in Heart 1 in 5, and
  under 1 when Off.
- **Two known bugs, both harmless to the data:**
  - the part-row at each stop goes to `min_19700101.csv` (8 rows in the week);
  - Off nights count touch-carried "worn" minutes.

### The battery

- **The gauge reads straight only in the middle of the charge.**
  - **Straight off the charger**, % sits at 100 and the remaining mAh is inflated: 212, 164
    and 135 mAh for a battery of about 125. It then falls by 1.5 to 2.8 mAh an hour as it
    settles.
  - **Near empty** it moves in big steps.
  - **A heavy load** (GPS) skews the next hours either way: up after the 25th's run; down
    at the end of 3 December's Off night and the start of 4 December's Full night.
  - So the nights that started at 100 % (Motion, Heart, Heart 1 in 5, and Off on
    1 December) **cannot be compared**. `probe_report.py` now leaves out nights that start
    at 98 % or more or end at 15 % or less.
- **Mid-charge nights, by the mAh slope** (the scripts' fits; heavy-load stretches left
  out):

  | Mode | Nights | Whole watch, mA |
  |---|---|---|
  | Full | 24 Nov, 26 Nov, 2 Dec | 0.67 to 0.90 (about 0.75 to 0.83) |
  | Off | 25 Nov (second half), 27 Nov (low), 3 Dec (first 8 h) | 0.45 to 0.77 (about 0.55 to 0.72) |

- **So Full costs about +0.1 to +0.2 mA** over the idle watch.
  - The idle watch's 0.55 to 0.7 mA agrees with the retailer's 10 days on about 125 mAh
    (0.52 mA).
  - At rest, Full means about 7 days on a charge instead of about 9. GPS sessions come on
    top of both.
  - This is far less than the desk study feared. The watch probably samples heart rate
    for its own daily figures anyway, so our subscription adds little to the optical
    sensor's cost. That is a guess, to put to UNA.
- **The split between movement and heart rate is not settled.**
  - Heart (0.75 mA in its second half) and Heart 1 in 5 (0.36 to 0.46) both started at
    100 %, and Motion's night is unusable.
  - **To settle it: charge in the morning, not the evening**, so the nights start in the
    middle of the charge.

### Sleep (the crude window; no Garmin or diary to check it against yet)

| Night | Mode | Asleep about | Hours | Still inside | Lowest 30 min HR |
|---|---|---|---|---|---|
| Tue 24 Nov | Full | 22:59 to 07:59* | 9.0 | 87 % | 42.3 |
| Thu 26 Nov | Full | 23:25 to 07:41 | 8.3 | 88 % | 41.0 |
| Sat 28 Nov | Motion | 00:31 to 07:51 | 7.3 | 88 % | - |
| Wed 2 Dec | Full | 23:22 to 07:22 | 8.0 | 87 % | 43.4 |
| Fri 4 Dec | Full | 22:23 to 07:08 | 8.8 | 75 % | 44.1 |

\* 07:59 is the window's end.

- Bedtimes run 22:23 to 00:31 (the Saturday latest) and wakes 07:08 to 07:59: a regular
  sleeper, which the Sleep Regularity Index will show.
- **Heart rate sits at exactly 40 bpm in 75 to 418 minutes a night.** With Jon's resting
  rate at 41, this is almost certainly **a floor in the watch's heart rate**: the lowest
  sleeping values are clipped. It is a question for UNA, and the energy model must not
  rely on values under about 42.
- **Night and day separate on every channel** (24 November above, the same all week):
  heart rate, arm stillness, ENMO, significant-motion and activity events, and the watch's
  temperature (29 to 33 °C at night).

### Naps, rest, and the still arm that is not rest

- Daytime spells of 20 minutes or more with the arm still:
  - **three look like naps**: heart rate near sleeping level, about 46 bpm (1 December
    13:25-13:53, 5 December 14:52-15:22, 24 November 20:04-20:51). Jon to confirm;
  - the rest are **rest** (54 to 61 bpm).
- ~~28 November 15:39-20:45: 170 still minutes at 102 bpm~~ **Withdrawn (5 December).**
  My scan joined two separate stretches across a gap:
  - the last two minutes before the battery ran flat at 15:40, which carried the 102 bpm;
  - 17:58-20:44, when the watch sat on the charger.
  - The real finding there is the next section's. Gap-aware scans only from here on.

### Off the wrist (revised 5 December, with `events.csv`)

**Two long stretches on a wall charger did the bedside-table test by accident:**
- 28 November 17:58-20:44, after the battery ran flat;
- 5 December 10:04-11:08.
- On a wall charger the probe keeps running. From a computer, USB stops it.

**`TOUCH_DETECT` is no use for this.** It said "on the wrist" for every one of the 256
charger minutes. It said "off" only 17 times all week.

**The optical sensor is unreliable off the wrist.**
- On 28 November it read zero every second: no heart rate.
- On 5 December it reported a phantom pulse, 40 to 85 bpm at trust about 1. Race's gate
  (trust 1 to 3) let it through.
- **So heart rate for sleep, rest and naps needs trust 2 or more, and worn minutes.**
  - Race's gate stays for exercise. By day, 55 % of worn minutes have a mean trust under 1.5.

**What does tell them apart is the arm's micro-movement.**
- Asleep, the 5-second angles still move: the minute's change has a median of 0.6° and is
  under 0.2° in 10.6 % of minutes. On the charger it is 0.0°.
- Asleep, trust is 2.7 and the watch reads 30 °C; on the charger, trust is 0 to 0.8 and
  it reads 25.5 °C.
- **Rule: 10 minutes or more in a row with the angle change under 0.2° means off the
  wrist.**
  - It caught every charger stretch (five runs).
  - It never fired in eleven nights of sleep or 7,830 daytime minutes.
- It needs the accelerometer, which costs little.
- The two daytime nap candidates pass it: 1 December, change 0.7°, trust 2.8; 5 December,
  0.4°, trust 2.8. The evening of 24 November passes too.

### Restarts and resets (`events.csv`, 39 service starts in eleven days)

- **USB mode:** almost every restart is charging from a computer (USB stop, then a
  restart), or a reboot while installing apps. Each loses the minutes the probe was
  stopped.
- **A flat battery** (Saturday 28 November, 15:40, after Friday's Off night began at 11 %)
  gave an orderly `COMMAND_APP_STOP`. The probe autostarted at 17:58 when the watch came
  back on the charger.
- **Four boots with no stop before them:**
  - 24 November 22:32: an app update (Jon);
  - **4 December 14:02**;
  - **5 December 12:57** (during activity, heart rate 105 to 119);
  - **5 December 13:57**, an hour later.
  - The last three to be asked. If they were not app installs, the watch reset itself.
    Each loses up to ten buffered minutes.
- The next build flushes every 5 rows.

### Gate SL0: the answer

**Go.**
- The watch can track sleep, rest and naps automatically, all day and night, at about 0.1
  to 0.2 mA, roughly two days of battery life out of nine.
- It works from movement, heart rate and the watch's temperature.
- Not possible through the SDK: HRV, breathing rate, SpO2, HRV-based stress and sleep
  stages.
- Still to settle:
  - the movement/heart-rate split (nights mid-charge);
  - the bedside hour;
  - a few nights against the Garmin or a diary, before SL1 tunes thresholds.

## The full app: proposed scope (for Jon to agree; SL1 starts in plan mode)

**What v1 shows** (from the catalogue, now with evidence):
- **Last night:** bedtime and wake time, time asleep, wakings and restless spells,
  sleeping heart rate and its lowest 30 minutes against your normal, and the watch's
  temperature change.
- **Naps and rest:**
  - a nap is a still spell of 20 minutes or more at near-sleeping heart rate;
  - rest is still, awake and near your resting rate;
  - a still arm with a raised heart rate is not rest.
- **Energy (0 to 100, all day):**
  - charged by sleep and rest, faster the further heart rate sits below your daytime
    normal;
  - drained by effort (the family's Edwards zones, and X apps' sessions via `act_*.json`)
    and by raised heart rate at rest;
  - its constants are Jon's to tune on these nights.
- **Readiness (morning):** sleep against need, sleeping heart rate against normal, and form
  from X Streak.
- **Regularity and sleep debt:** from 7 nights.
- **Optional:** the how-you-feel check-in (Jon to decide).
- **Not in v1:** sleep stages, HRV, SpO2, breathing rate.

**Worn or not** (revised 5 December): **the arm's micro-movement**, not the touch sensor (see "Off the wrist").
Sleep, rest and naps use heart rate only at trust 2 or more.

**How it runs**, from the probe's figures:
- **Movement all the time** (10 Hz, batched more than now: fewer wakes).
- **Heart rate:** every second in the sleep window; by day either every second (+0.1 to
  0.2 mA) or one minute in five. **Jon to choose**, once the split is measured.
- **The watch's daily figures:** read hourly.
- **Rows:** a compact minute row (the probe's, trimmed), flushed every 5 rows at night.

**Phases** (as planned in "Proposed phases"):
- **SL1, the pure core:** the window finder, minute scoring, naps, energy, readiness.
  Host-tested on **these eleven nights and days as fixtures** (Jon to agree that his data
  goes in the private repo).
- **SL2:** the resident app and its screens.
- **SL3:** the glance and the family.
- **SL5:** the store.
- SL4 (HRV) is dropped unless UNA adds beat timing.

---

## SL1: the core (5 December 2026)

**Jon's go and his answers** (5 December 2026):
- build the full app;
- his logs may go in the repo as test data;
- an optional check-in;
- daytime heart rate every second, with a Battery saver setting (one minute in five by day);
- the score is called **Energy**;
- the default sleep need is **8 hours**.

**Built:** `Software/Libs/Core` (namespace `XEnergy`; pure, no heap, no SDK).
- **`Minute` and `MinuteBuilder`:** a minute's record. It is the probe's `MinuteEpoch`, trimmed:
  - the largest 5-second arm step and the summed change;
  - ENMO;
  - heart rate at trust 2 or more (*good*) and at Race's gate (*any*);
  - temperature, charging and significant motion.
- **`Sleep`:**
  - worn or not;
  - still and inactive minutes;
  - the main sleep window;
  - the night's numbers;
  - the labels.
- **`Day`:** naps, rest, raised heart rate at rest, and the day's resting rate.
- **`Baselines`:** 14-day medians, none until 3 exist.
- **`Energy`.**
- **`Morning`:** readiness, sleep debt, the Sleep Regularity Index, the spread of clock times.
- **`CheckIn`.**
- **`CivilDate`:** a copy of the probe's.
- **`Software/Libs/Link`:** a copy of `hybridx-link`, for the Edwards zones and, later, `StreakNow`.
  `x-energy` is added to `check-link-copies.sh`.

**The rules, and where each comes from:**

| Rule | Value | Source |
|---|---|---|
| Still minute | no 5-second step over 5° | van Hees et al. 2015 |
| Inactive | in 5 or more still minutes in a row | van Hees 2015 ("5 minutes or more") |
| Off the wrist | 10 or more minutes in a row with the angle change under 0.2°, or charging | ours, from the probe week ("Off the wrist") |
| The night's window | 30-minute stretches at least 80 % still, joined across gaps of 60 minutes or less, touching 00:00-06:00, not 15 bpm or more above daytime resting; the longest. Searched 18:00 to 14:00 | **ours**, tuned on the probe nights. HDCZA (van Hees 2018) is the published method of this kind. Its exact parameters could not be fetched here (the paper's sites are outside this session's network); to check against it later |
| Asleep, awake in the night, wakings | inactive minutes inside the window; the others; runs of 3 or more not inactive | van Hees 2015 for asleep; ours for wakings |
| Nap | 20 or more inactive minutes, 80 % of the spell, good HR at most sleeping baseline + 8 | ours |
| Rest; raised HR at rest | 10 or more still minutes at most resting + 10; or resting + 15 or more | ours |
| Daytime resting HR | 25th percentile of good HR over still, worn, awake minutes (30 or more) | ours |
| The heart-rate floor | minutes asleep whose lowest reading is 40 or below are counted | SL0 finding |
| Effort zones | Edwards: 50/60/70/80/90 % of maximum, one to five points | Edwards 1993, as the family's `TrainingLoad.hpp`. The app uses the watch's own thresholds |
| Sleep Regularity Index | -100 to 100: 100 means the same times every day, 0 means random | Phillips et al. 2017 |
| Readiness | sleep against need 45 %, sleeping HR against normal 35 % (10 points a bpm over), the week's debt 20 % (a point per 6 minutes); the lowest part under 80 named | ours, provisional |

**Energy's constants** (`EnergyConstants`; **ours, provisional, for Jon to tune**):

| Per minute | Value |
|---|---|
| Asleep or napping | 0.4 % of the gap to 100, plus 0.02 % for each bpm below daytime resting (up to 15; 5 assumed without a reading) |
| Rest | +0.015 points |
| Awake | -0.045 points (2.7 an hour) |
| Awake in the night | -0.010 |
| Effort | -0.070 per Edwards point (zone 3 for an hour: -12.6) |
| Raised HR at rest | -0.030 on top of awake |
| Below 25 points (the knee) | every drain above scaled by Energy / 25, so Energy slows towards 0 and never sits there (Jon, Gate SL2: "never sits at 0"); charges unchanged |
| Off the wrist, no data | held |

- Sleep charges a share of the gap, not a fixed amount, so a good night lifts Energy near the top
  whatever the evening left, and it never overshoots.
- A first, fixed-rate model drifted to 0 at every bedtime.

**On Jon's week** (`Tests/Host/golden/probe_week.md`, from `energy_replay`; charts in `docs/review/`):

| Night | Asleep | Woke | Time asleep | Awake in night | Wakings | Lowest 30 min HR | Energy bed > wake | Readiness |
|---|---|---|---|---|---|---|---|---|
| Tue 24 Nov | 23:14 | 08:06 | 7h17 | 95 min | 10 | 41.9 | 10 > 89 | 92 |
| Thu 26 Nov | 23:40 | 07:40 | 6h48 | 72 min | 8 | 40.8 (328 min on the floor) | 4 > 85 | 84 |
| Sat 28 Nov (Motion) | 00:38 | 07:45 | 6h04 | 63 min | 7 | - | 10 > 85 | 71, sleep debt |
| Wed 2 Dec | 23:37 | 07:18 | 6h03 | 98 min | 14 | 42.4 | 8 > 85 | 65, sleep debt |
| Fri 4 Dec | 00:48 | 07:00 | 4h54 | 78 min | 10 | 44.2 | 0 > 74 | 57, sleep debt |

- **The other six nights had no movement data** (Off, Heart, Heart 1 in 5), so they say so.
  - In the replay only, Energy restarts at 50 at 08:00 after them, so the next day is readable.
  - The app always records movement.
- **Energy by day:**
  - 74 to 89 on waking;
  - down to 10 to 25 by midnight after run days (25 and 27 November, 3 December);
  - 36 on an ordinary Sunday (29 November).
- **Off the wrist:** both charger stretches (28 November evening, 5 December 10:05-11:08) are
  marked, and no minute of any night is.
- **Naps and rest:**
  - the 5 December nap (14:52, 29 minutes at 46) is found;
  - 1 December 13:25 is called rest at 44 bpm: too few inactive minutes for a nap;
  - 27 November's evening shows raised heart rate at rest (68 to 69 against about 49), after
    the long run.
- **The regularity index has too few known whole days in the probe week** (the nights without
  movement), so it is "-". The spread of onsets is 41 minutes, of wake times 25.

**Verified:**
- 80 host tests: the probe's 39 and 41 new (unit, behaviour on the real week, golden).
- The core compiles for the watch (`arm-none-eabi-g++ -mcpu=cortex-m33 ... -fno-exceptions
  -fno-rtti -Wall -Wextra`, no warnings): about 5 KB of code, no static data.
- `check-link-copies.sh` passes for 8 apps.
- The golden file matches `energy_replay`.
- The 12 charts were looked at.

**The SL1 gate: for Jon to check** (on `docs/review/day-*.png` and the golden table):
1. **Bed and wake times:** are the five nights' times right, from memory? Above all 4 December:
   asleep at 00:48, though the crude window said 22:23. The evening before was still, at 55 to
   80 bpm.
2. **Time asleep and wakings:**
   - The rule counts asleep only in 5-minute still runs, so 63 to 98 minutes awake and 7 to 14
     wakings a night. Too strict for how the nights felt?
   - A looser rule would count every still minute.
3. **Energy's shape:** 74 to 89 on waking, 10 to 36 by midnight, lower after runs. Right, too
   harsh, or too soft? The levers:
   - awake drain (2.7 an hour);
   - effort (12.6 an hour in zone 3);
   - the sleep rate.
4. **Readiness:** "sleep debt" leads most mornings, because time asleep is under the 8-hour
   need on most nights. Fair, or should debt weigh less?
5. **1 December 13:25 (44 bpm):** a nap or not?

### The SL1 gate: Jon's answers (5 December 2026)

1. **4 December:** "a late one and about that time". The core's 00:48 onset stands.
2. **Time asleep and wakings** (the 5-minute rule, 63 to 98 minutes awake, 7 to 14 wakings):
   "looks good". The rule stays.
3. **Energy's shape** (74 to 89 on waking, 10 to 36 by midnight, lower after runs): "probably
   also fair". The constants stay as they are.
4. **Readiness** (sleep debt leading most mornings): fair. "A few short nights and late nights,
   so energy has not been full", and the app "can't assume full energy in the morning after short
   or disturbed nights".
   - That is how the model already works. Sleep charges only while asleep, by a share of the gap,
     so a short night stops short: 74 after 4h54 on 4 December, against 85 to 89 after longer
     nights.
   - Awake in the night drains a little.
   - No change.
5. **1 December 13:25 at 44 bpm:** "possibly a nap, rest". It stays rest: the rule needs 20
   inactive minutes, and borderline spells fall to the cautious side.

**SL1 passed.** The core, its rules and its constants are as committed (`golden/probe_week.md`
unchanged). Next: SL2, the resident app and its screens, planned in plan mode first.

---

## SL2: the resident app (5 December 2026)

Planned in plan mode (approved 5 December). **X Energy** is a Utility that starts at boot
(`APP_AUTOSTART On`) and records day and night. Its screen opens and closes over the service; the
service never exits because the screen closed. Gate SL2 is two weeks on Jon's wrist
(`docs/WATCH_TEST.md`).

### What is built

**The core, live** (`Software/Libs/Core`; committed first, 8b1cff1):
- **`Tracker`:** keeps the minutes not yet settled in a fixed span, from a frontier F to now, and
  re-runs the SL1 rules over it every minute.
  - The screens always show the core's own answer for the data so far.
  - F moves only to a cut nothing can straddle:
    - at least 10 minutes behind now;
    - after 3 minutes that are not still;
    - never past 18:00 while that evening's night is open;
    - at least 30 minutes at a time, to keep rewrites down.
  - **A night settles** at 14:00, or from 06:40 once its last inactive block is 100 minutes gone.
    - The plan said 90 minutes. It is 100: the 60-minute merge gap, the 30-minute stretch and the
      10-minute frozen run.
    - The day settles with the night, in the replay's order.
  - **A full span** (1,440 minutes, a watch left on a table for a day) is settled as it stands, an
    hour at a time, and `events.csv` says so.
- **`Record` and the ring:** a 16-byte minute in a ten-day ring file.
- **`Recorder`:** writes the files.
- **`StateCodec`:** the state, versioned, with a CRC.
- **`History`:** the last 28 nights and days.
- **`HeartPlan`:** Battery saver's schedule.
- **`Text`:** the screens' words, header-only.
- **The replay's nap rule is now causal:** day d uses nights up to d-1. The golden did not change.

**The service** (`Software/Libs/App`, started from the probe's):
- **Sensors**, all in the probe's watch-proven shapes:
  - the accelerometer at 10 Hz, in 1-second batches;
  - `HEART_RATE_EX` every second, or by `HeartPlan` with Battery saver on;
  - the temperature;
  - charging, and the battery level each hour.
- **Each minute:** a `Minute` from the SL1 `MinuteBuilder`, handed to the `Tracker`.
- **Files:** written every 5 minutes and at each settle.
- **Settings:** read again from `app_config.json` each time the app opens, so the phone's changes
  reach a resident service (`Docs/app-config-fields.md` §7.2).
- **Heart-rate zones:** the watch's own, for effort (`RequestSystemSettings`). X Run's, if the
  watch has none.
- **Messages to the screen:** six snapshots when it opens (Home, Night, Today, Trends, Regularity,
  Settings), then three a minute, and Trends and Regularity at a settle. The GUI's queue holds ten.
- **From the screen:** check-in, Battery saver, sleep need, refresh.

**The screens** (`Software/Apps/LVGL-GUI`, as Streak's; `docs/screens/sl2-*.png`):

| Screen | What it shows | Keys |
|---|---|---|
| **Energy (Home)** | The number on a ring; the state (Awake, Resting, Asleep, Off the wrist, Charging); the last 24 hours as a line; from 04:00 to noon, this morning's readiness | L1/L2: Last night, Today. R1: the menu. R2: exit |
| **Last night** | Asleep and woke, time asleep against the need, readiness and what held it back. "so far" until the night settles | R1: the detail |
| **Night: sleep / Night: heart** | Awake in the night, wakings, efficiency, Energy at bed and on waking, the 7-day debt; sleeping heart rate, the lowest 30 minutes against normal, minutes on the 40 bpm floor, temperature against normal | L1/L2 |
| **Today** | Energy since waking, low to high; resting heart rate against normal; naps, rest and raised heart rate at rest; the check-in | R1: the list (5 a page) |
| **Menu** (the SDK's WheelMenu) | Trends, Check-in, Settings | |
| **Trends** (4 pages) | Time asleep (7 nights against the need); night heart (14 nights' lowest 30 minutes against normal now); Energy on waking; Regularity (SRI, bed and wake times, how much they vary, sleep debt) | L1/L2 |
| **Check-in** | How you feel (Very stressed to Calm), then Caffeine, Alcohol, Late meal, Unwell, then Save | |
| **Settings** | Battery saver; Sleep need (6 to 10 hours, in 15 minutes); About (version, days recorded, "A wellness app, not a medical device.") | |

- **For the first three nights** the screens say "Learning: night 1 of 3", with no naps or rest yet.
- **The text-fit audit** (`docs/experiments/audit.sh`, from Sauna's and Ride's) draws every screen with
  its widest text, measured with LVGL. Text must stay clear of the bezel arcs (Home's of the ring), never
  be cut, and never touch other text.

**The simulator:** started from the probe's. It has no accelerometer, so `Software/Output/sim_motion`
(`still`, `moving` or `off`) gives the minute matching arm angles. With no file, the arm is still from
23:00 to 07:00 and moving otherwise. This is simulator-only code (`#ifdef SIMULATOR`).

**The watch build:** `Software/Apps/XEnergy-CMake`:
- `APP_NAME XEnergy`, `APP_USER_NAME "X Energy"`, a Utility.
- APP_ID `A2D0E516924D45FE`, the portal's (11 December 2026). The development one was `6B7557C2775E08B8`
  (the first 16 characters of md5("XEnergy")). A store install's folder is the App ID (`Apps/A2D0E516924D45FE`).
- Tags `energy-vX.Y.Z`, through `Software/cmake/energy-version.cmake`. Untagged builds are 0.1.0.
- The phone settings `sleepNeedMin` (480, 360 to 600) and `batterySaver` (off) are in
  `Resources/app-manifest.json` and `AppConfigFields.cpp`. CI checks the two agree.
- Placeholder icons (`Resources/make_icons.py`, a moon and a bolt). The brand comes at SL5.
- CI builds `XEnergy_<version>.uapp` into `watch-apps`.

### Files (`XEnergy/Data/`)

| File | What |
|---|---|
| `minutes.bin` | Every minute: a ring of 16-byte records, ten days (230 KB). Each minute has a fixed slot by its UTC minute; settled minutes are rewritten with their final label and Energy |
| `state.bin` (+ `.bak`) | The frontier, Energy there, the open day, the baselines, 28 nights and days, the zones, the last check-in. Versioned, CRC, written through SafeFile (X Run's) |
| `nights.csv`, `days.csv` | One line a night and a day, as settled |
| `checkins.csv` | Each check-in: time, feel 1 to 5, tags |
| `events.csv` | Starts and stops with uptime, the first minute, settles, forced settles, write errors, Battery saver, the battery each hour |

- **After a restart,** the open span is reloaded from the ring, so nothing but the minutes since the
  last write (5 at most) is lost.
- **Every night recorded is a test.** `energy_replay --data <app folder>` reads `minutes.bin` back
  through the batch core and says how many settled minutes it labels the same.

### Changes made while looking at the screens

- **Today's Energy range runs from waking, not from midnight.**
  - From midnight, the low was last night's bedtime every morning ("0 - 74").
  - From waking, the minutes still in the span are exact; the part already settled uses the 24-hour
    line's ten-minute points; and the core's own Energy on waking is included.
  - Before waking, or with no night found, it falls back to the whole day, labelled "Energy, low to
    high".
- **Regularity's sleep debt** now covers the last seven nights *found*, as readiness's does.
  - It had taken the found nights among the last seven, so it disagreed with Last night (6h 59m
    against 8h 54m on the probe week, where six nights have no movement).
- **Trends' heart line** reads "Normal now". Night: heart's "Your normal" is the normal that night was
  judged against, so the two can differ by a few tenths.
- **Trends counts and names only what it shows.**
  - On waking counts the mornings that have a bar. It had said "11 mornings" over 5 bars: the probe
    week's six nights without movement have none.
  - "This morning" and "Last night" are used only when the newest value is last night's, by Today's
    date. Until last night settles (about 100 minutes after waking), the newest is the night before,
    and the line reads "Latest".
- **Readiness on a night still in progress is hidden before 04:00.** At 03:30 it was 13, from half a
  night.

### Memory and size (the watch build, local recipe)

| | text | data | bss | total |
|---|---|---|---|---|
| Service | 47,252 | 820 | 60,488 | 108,560 B, inside the default 500 KB |
| GUI | 224,696 | 2,652 | 139,260 | |

- The span (1,440 minutes) and the service live in static storage. No heap in the minute loop.
- The service's stack is 10 KB. The deepest core frame is `decodeState`, at 1,224 B.
- `XEnergy_0.1.0.uapp` is 281,732 bytes.

### Verified (here)

- **Host tests:** 110 pass.
  - Jon's week, fed a minute at a time through the Tracker, equals the batch golden: every minute's
    label and Energy, every night and day.
  - Early settles equal 14:00's answers.
  - Restarts through `state.bin` and the ring carry on exactly.
  - Also covered: the ring's slots and garbage, the state's round trip and corruption, Battery saver's
    schedule, and the words.
- **The core on the watch's compiler** (`-fno-exceptions -fno-rtti -Wall -Wextra`): no warnings.
- **The whole app:** built with Trail Quest's local recipe, into `build/arm-app`.
- **`docs/experiments/audit.sh`:** 0 problems, across 38 worst-case screens.
- **`docs/experiments/capture_screens.sh`:** ALL PASS. It walks every screen on four pretend watches
  (`make_watch`), each from Jon's probe week moved to end at a chosen time, into `docs/screens/sl2-*.png`.
  Each screen was looked at.
  - **A, 09:30 the morning after 4 December:** every screen. The check-in is saved to `checkins.csv`
    ("Good" with Caffeine). Battery saver and an 8h 15m need are written to `app_config.json`.
  - **B, 03:30:** asleep, the night so far.
  - **C, a new wearer** (two nights): learning.
  - **D, an empty watch:** the first start.
- **`docs/experiments/sim_run.sh`:** ALL PASS. A live recording with the motion mock, stopped as the
  kernel stops it, then started again:
  - `events.csv` has start 1, the first minute, stop and start 2;
  - the second start reloads the span from the ring;
  - one record a minute, none missing or repeated;
  - every minute worn;
  - Energy carries on across the restart, a tenth at a time.
- **`validate_app_config.py`:** the two fields agree, with their bounds.

### Seen in the simulator, for Jon to judge on the watch

- **Home's state is the latest minute's own label.** In the small hours it can read "Awake" until the
  night's window takes that minute in (B at 03:30: "Awake", while Last night says asleep from 00:48).
- **Today's resting heart rate reads low early in the day.** At 09:30 it was 44, against a normal of 53:
  the 25th percentile of the morning's still minutes, mostly just after waking. It rises as the day
  fills.
- **Energy can reach 0 at a late bedtime** (4 December, asleep at 00:48). Sleep charges by a share of
  the gap, so it still recovers: 74 by 07:00.
- **The probe week's gaps show in the trends:** six nights without movement, and no regularity index.
  The app always records movement, so a real fortnight should fill them.

### Not in SL2

- The glance, `energy_now.json`, Streak and X Training: SL3.
- Sessions from `act_*.json`: effort comes from heart-rate zones only until SL3.
- The store, the brand and the portal's App ID: SL5.
- A smart alarm, or buzzes.

## Gate SL2: Jon's first week (11 December 2026)

Jon wore X Energy from Sunday 6 December (08:29) to Friday 11 December (11:28) and sent its `Data/`
folder: about five days, not the two weeks `WATCH_TEST.md` asks for. He asked to move on to SL3
with it. The folder is now a test (`Tests/Host/fixtures/app-week-1/`, his consent as for the probe
week): `Golden.AppWeek1` keeps its replay (`golden/app_week_1.md`), and
`AppWeek.StoredLabelsEqualReplay` checks the labels the watch stored.

**What it showed:**

- **Live equals batch on the watch.** Every minute the watch stored with a settled label, 7,281 of
  7,281, has the label the batch replay gives the same minutes.
- **All five nights were found**, the evening of the 6th to the morning of the 11th:

  | Night | Asleep | Woke | Time asleep | Readiness | Driver | Energy bed > wake (SL2) | (SL3, knee 25) |
  |---|---|---|---|---|---|---|---|
  | 6 Dec | 21:03 | 05:00 | 5h14 | 67 | short night | 1 > 79 | 10 > 81 |
  | 7 Dec | 22:42 | 06:54 | 6h32 | 74 | sleep debt | 7 > 87 | 13 > 87 |
  | 8 Dec | 23:07 | 05:00 | 4h55 | 51 | sleep debt | 30 > 84 | 31 > 85 |
  | 9 Dec | 22:42 | 04:56 | 4h56 | 60 | sleep debt | 5 > 77 | 12 > 78 |
  | 10 Dec | 22:49 | 07:21 | 5h59 | 63 | sleep debt | 2 > 81 | 11 > 83 |

  Jon judged the time asleep **about right**: the 5-minute inactive rule stays.
- **Energy sat at 0 at bedtime on long days** (the SL2 column). Jon's answer: it should **never sit at
  0**; a long, hard day still ends low, about 5 to 15. Hence the knee (SL3, below).
- **Restarts:** eight service starts. Three in ten minutes on the 7th (12:32 to 12:49, an install);
  one stop of 40 minutes on the 8th (07:55 to 08:35, then a charge); the rest at the chargers. The
  ring has 7,315 of the 7,380 minutes from first start to last; the 65 missing are the minutes it
  was stopped (12, 39 and 14 minutes), and each start carried on from `state.bin`.
- **The battery:** about 0.55 % an hour while X Energy ran, about 7.5 days a charge, as SL0 found
  with the probe.

**Carried to Gate SL3 (not yet tried):**

- **Battery saver** was never switched on.
- **The other X apps** were not opened while X Energy ran: they must still open and record.
- **Charging over USB stops the app** (the kernel's doing). Those minutes are off the wrist anyway;
  the next start picks up where it stopped.
- **The battery gauge sits at 100** for 30 to 37 hours after a full charge, then falls faster (the
  gauge, not the app; SL0 saw the same).

## SL3: Energy across the family (11 December 2026)

Planned in plan mode (approved 11 December). Jon chose: the glance, Energy in the X apps' FIT files,
and Streak's Your numbers; not readiness in X Training.

### The knee: Energy never sits at 0

`EnergyConstants::drainKnee = 25000` (25 points; `Energy.cpp`). Below it, every drain (awake,
awake in the night, effort, raised heart rate) is scaled by E / 25, rounded towards zero; charges are
unchanged. Energy falls ever more slowly towards 0 and never reaches it. **Ours** (the rules table
above).

The plan proposed 40. A sweep of Jon's week (bedtime Energy, knee 0 / 20 / 25 / 30 / 40) showed 40
ending his long days at 15 to 17, above his "about 5 to 15":

| Bedtime | 0 (SL2) | 20 | 25 | 30 | 40 |
|---|---|---|---|---|---|
| 6 Dec | 1 | 8 | 10 | 11 | 15 |
| 9 Dec | 5 | 10 | 12 | 13 | 17 |
| 10 Dec | 2 | 9 | 11 | 13 | 17 |
| Probe week, 4 Dec | 0 | 7 | 9 | 11 | 15 |

25 puts them at 9 to 14. The day lows of Jon's week went from 1, 7, 30, 5, 2, 24 to 10, 13, 31, 12,
11, 31; the probe week's bedtimes from 10, 4, 10, 8, 0 to 14, 11, 14, 13, 9. Readiness does not use
Energy, so it is unchanged. Both goldens were regenerated; `TrackerTest` still holds the live
tracker to them. `Energy.DrainsEaseBelowTheKnee` checks the scaling and that 16 hours at zone 5 from
the knee stays above 0.

### `energy_now.json`: X Energy's figures for the family

The codec is the activity link's (`hybridx-link/Software/Libs/Link/EnergyNow.hpp`, copied into every
app). X Energy is its only writer, through its SafeFile (temporary, backup, primary):

```
{"v":1,"utc":1796915100,"day":20797,"min":905,"e":683,"lab":5,"chg":0,"ln":3,
 "n":[20796,1369,441,359,810,1],"r":[20797,63,4,0]}
```

- `utc`, `day`, `min`: the last minute; `e`: Energy then, in tenths; `lab`: its state (the core's
  `Label` codes; `static_assert`s hold them equal); `chg`: charging; `ln`: learnt nights (0 to 3).
- `n` (optional): last night: the evening's day, bed and wake (minutes of the day), minutes asleep,
  Energy on waking (tenths), settled.
- `r` (optional): readiness: the morning's day, readiness, its driver, "so far". Only from 04:00 on
  the morning after the night it is for.
- At most 192 bytes; integers only, none negative; every field range-checked on reading; a bad `n`
  or `r` is dropped on its own.
- **When X Energy writes it** (`NowFile.hpp`, host-tested): at once when anything but the clock and
  Energy changes (the state, the night, readiness); when Energy changes, at most every 5 minutes;
  every 30 minutes regardless; at once if the clock goes back.
- **A reader takes it as now only while it is fresh**: written in the last 45 minutes (up to 2
  minutes ahead allowed), with a clock. Readiness counts only on its own morning.

### The glance

`Software/Libs/Glance` and `Apps/XEnergyGlance-CMake` (its own listing; App ID `136B65C77CA54C9A`, the
portal's, 11 December 2026; the development one was `AC1DBD80CF090AA9`, md5 of "XEnergyGlance"). It reads `energy_now.json` (then its `.bak`) when shown
and never writes. Text and filled rectangles only; letters only in the 18 and 20 point faces, which
hold ASCII alone (no middle dot); every wording within the 196 px band (`GlanceTest`).

| State | Line 1 | Line 2 |
|---|---|---|
| Morning (readiness today, before noon) | Energy 68 and a bar | "Slept 5h59, ready 63" |
| Now | Energy 68 and a bar | "Energised, woke 81": Energy's level, and the wake figure once the night is settled ("Energy's five words", below) |
| Learning (under three nights) | Energy 50 and a bar | "Learning: night 1 of 3" |
| Stale (today, but over 45 minutes old) | "Energy 68", grey | "At 14:05" |
| Not running / no file / no date | "X Energy" | "Open X Energy" / "Set the watch's date" |

"Readiness" spelt out is 218 px with the night: past the band, so the morning line says "ready".
The bar's colour is by Energy's level (80 green, 60 cyan, 40 pale cyan, 20 amber, below brown). A preview of every state from
the real layout code: `docs/experiments/glance_preview.py` (`Tests/Host/tools/glance_preview`).

### Energy in the X apps' FIT files

Run, X Training, Race, Trail, Workout and Ride each add three developer fields to the **session**:
`energy_start`, `energy_end` and `readiness`, UInt8, whole points, field numbers 20, 21 and 22 in
every app (free in all six), with FIT's invalid value (0xFF) when there is no fresh file. The UNA app
makes a card of each developer field, titled from its name (X Sauna NOTES, Gate SA3), so Jon should
see "Energy start", "Energy end" and "Readiness".

- The rule is shared, in the link (`EnergySession`, `energyAtStart`, `energyAtEnd`): Energy and this
  morning's readiness at the first timer start; Energy again at the stop (Race: at the finish, so an
  undone finish reads it again; X Run's treadmill run: at the stop, not after the distance is
  entered; X Run's parked run: its first start's, kept in the journal, X Run NOTES "Resume later").
  If readiness settled during the session, the end takes it.
- Each app reads the file with its own SafeFile, 192 bytes on the stack, at the start and the stop
  only.
- `energy_end` can be up to 5 minutes old (X Energy writes a changing Energy at most every 5).
- Checked: Workout's and Ride's `fit_check.sh` (an `energy` scenario with the fields set; every other
  scenario has them invalid); the family check (a pretend X Energy writing the file; "Verified", below).

### Streak: Your numbers

`FamilyReader` reads the file (primary, then backup) into `FamilyView::energy` (8 bytes; the
`DASH_VIEW` message still fits the pool). `DashWords` adds, after today's plan:

- **Energy**: "68 · energised" (Energy's level in lower case; "charging" while it charges, "off the
  wrist" off it; the figure alone for no data); "Open X Energy" when the file is old (amber, except on the highlighted row, which the
  wheel draws white); "Date not set" with no clock; "Needs
  X Energy" with no file.
- **Readiness**: "63 · short night", this morning's only, while X Energy runs.

Seven rows at most (`kMaxRows`). The screens: `hybridx-streak/docs/experiments/capture_dash.sh`
(`sl3-*.png`, its pretend watches from `sim_fixtures_dash.sh`, `ENERGY=fresh|old|charging|none`).

### Verified (here, 11 December 2026)

- **Host tests:** X Energy 127 (the knee, both goldens, `TrackerTest`, app-week-1, `NowFile`, the
  glance's wordings); hybridx-link 68 (`EnergyNow`: round trip, garbage, ranges, staleness, an
  activity's three fields); Streak 217 (`FamilyReader`, the rows); Run 204, X Training 229, Race 145,
  Trail 149, Workout 125, Ride 112.
- **X Energy in the simulator:** `sim_run.sh` all pass, `energy_now.json` included (Energy 50 against
  the screen's 49.8); `audit.sh` no problems; `capture_screens.sh` all pass, and the ten screens
  whose Energy the knee changed are refreshed (Night: sleep "0 to 74" is now "9 to 76").
- **The glance:** `glance_preview.py`, every state looked at.
- **FIT files:** Workout's and Ride's `fit_check.sh`, every scenario (the `energy` one carries
  72/64/58; the rest have the fields invalid).
- **The family check** (`family_check.sh`, a pretend X Energy rewriting the file every 20 s, Energy
  falling a point a minute): every app's `.fit` carries Energy at its start and end within a point of
  the file's, and readiness 63 (X Training 90 > 83, Run 83 > 81, Race 81 > 80, Trail 80 > 78, the
  three Workouts 78 > 76, 76 > 75, 74 > 73, Ride 73 > 71); both Streak opens read "fresh 71,
  readiness 63"; every earlier check still passes.
- **Watch builds** (Trail Quest's recipe, compile checks only): X Energy 284,332 bytes, its glance
  29,900; Run 525,076, X Training 574,200, Race 387,868, Trail 463,216, Workout 335,228, Ride
  340,012, Streak 312,244.
- `check-link-copies.sh`, `check-family-copies.sh` and every app's `validate_app_config.py`: clean.

### Not in SL3

- Readiness in X Training (not chosen).
- Sessions from `act_*.json` feeding Energy's effort: still heart-rate zones only.
- The store and the brand: SL5.

## Energy's five words (11 December 2026)

Jon, with the glance on his wrist ("Energy 46 / Awake, woke on 81"): the user does not need telling they
are awake; the word should say where their Energy stands. His words: **Drained, Low, Balanced, Energised,
Fully charged**. By fifths, one rule for every screen (`energyLevel`, `energyLevelWord` and
`energyLevelShown` in hybridx-link's `EnergyNow.hpp`, header-only, so every GUI can use it):

| Energy | Word | App (`Palette::energy`) | Glance bar |
|---|---|---|---|
| 80 to 100 | Fully charged | LIME_SOFT | GREEN |
| 60 to 79 | Energised | CYAN | CYAN |
| 40 to 59 | Balanced | CYAN_LIGHT | CYAN_LIGHT |
| 20 to 39 | Low | YELLOW_DARK (amber) | YELLOW_DARK |
| 0 to 19 | Drained | ORANGE_DARK | BROWN |

- Over Jon's two weeks he woke on 76 to 90 (Fully charged, now and then Energised), and his long days
  ended on 9 to 14 (Drained), as he wanted those days to end.
- **Where:** Home's word under the number (`Text::energyWord`; the state line above it stays, the app
  being where the detail is); the glance's line 2; Streak's Your numbers ("68 · energised", lower case
  as its other rows). The ring, the 24-hour line and the Trends bars take the level's colour.
- **Not measured, not a level:** charging, off the wrist and no data keep their state word ("Charging",
  "Off the wrist, woke 81"), because Energy is not being measured then.
- **The glance says "woke 81", not "woke on 81":** "Balanced, woke on 81" is 197 px, one past the 196 px
  band, and one wording for every level reads the same all day. "Fully charged" stands alone (204 px with
  its waking); at 80 and over the waking is close to it anyway. `GlanceTest.EnergysFiveWords` checks
  every level from 0 to 100 against the band.
- **Checked:** the link's `LevelWordsByFifths`, X Energy's `Text` and `Glance` tests, Streak's `DashText`;
  the glance preview (every level); `audit.sh`, 0 problems.

## The portal's App IDs (11 December 2026)

X Energy `A2D0E516924D45FE` and the X Energy Glance `136B65C77CA54C9A`, from Jon. Each is in its CMake
file; the app's also in its manifest and simulator. A store install lives in `Apps/A2D0E516924D45FE`, so
moving from a development install means copying `Data/` across (or it learns again for three nights) and
deleting the development `.uapp` first: two copies would both start at boot and both write
`energy_now.json`. The rest of SL5 (the packager, the brand, the images, previews and listing) is in "SL5" below.

## SL5: the store release (11 December 2026)

Jon: "Let's start the SL5 phase so I can test the final app alongside the other updated apps" (after publishing the
December release of the X apps, which save Energy and show it in Streak). His choices: the **Charge** colourway, and
X Energy **off the family card**, as Hybrid Clock.

### What is built

- **The version:** untagged builds are `0.0.0-dev` (`Software/cmake/energy-version.cmake`; they were 0.1.0), as Hybrid
  Clock's, so the packager treats them as dry runs. An `energy-vX.Y.Z` tag, or `-DBUILD_VERSION`, sets the version.
- **The packager** `Utilities/pack-store-zip.sh [--glance] [--expect-version X.Y.Z]`, X Training's with X Energy's names: the
  `.uapp`, the manifest (appVersion and minKernelVersion stamped from the binary), the icon and the previews. It refuses a
  version other than the expected one, a development App ID (`6B7557C2775E08B8`, the glance's `AC1DBD80CF090AA9`) in a
  release, and App IDs that disagree between the CMake files, the manifests and the simulator; the SDK's validators and the
  portal's own manifest rule must pass.
- **The glance's manifest** `Resources/Glance/app-manifest.json` (type glance, the portal's `136B65C77CA54C9A`), checked by CI.
  The app's manifest's appVersion reads 1.0.0 (the packager writes the real one).
- **CI:** "X Energy store packages", a dry run unless the push is an `energy-v*` tag; artifacts `energy-store-zip` and
  `energy-glance-store-zip`. One tag releases both.
- **The brand** (`hybridx-link/Tools/Brand/`): the Charge colourway (night black `#0E1311`, lime `#A3E635`, the app's sleep
  lavender `#A5A6F6`, light `#F3F8EA`); the glyph `g_energy`, a crescent moon with a bolt in its hollow (no gauge, which is
  X Run's; no battery), on a lime disc for the watch (grid colours `(170, 255, 0)` and black), reversed onto night black for
  the glance's store icon. `Resources/make_icons.py` (the placeholder moon and bolt) is gone, as the other apps' were.
- **Previews:** `docs/experiments/store_previews.sh` picks eight of `capture_screens.sh`'s screens (Home, Last night, the
  night's detail, Today, Time asleep, Energy on waking, the check-in, Settings) and cuts each back to the bare 480 × 480
  screen (the captures sit on a 520 bezel). The glance's four come from `glance_preview.py --store`.
- **Store images:** `store_images.py energy energy-glance` into `docs/store/` and `docs/store/glance/`, all 1080 × 1080 (Jon
  asked for square images, 11 December 2026): a square banner (as Hybrid Clock's; `01-banner-wide.png` is the 1920 × 1080
  one), then five cards (Energy all day, Sleep found by itself, Ready each morning, Your trends, Works with your X apps) and
  the glance's three. The square banner now takes the listing's badge and glance icon, an optional `"square_title"`, and
  fails if its text runs into the icon (the glance's first try did: the icon goes on after the text is measured). The "links" card now takes its content from the listing (the clock's is unchanged, byte for byte), and the
  images' check now also fails on text within 8 px of a card's edge: the first links card ran off the right edge and the
  contrast check could not see it.
- **The listing** `docs/store/LISTING.md`, paste-ready as Hybrid Clock's (each listing's name, descriptions and release
  notes in plain-text boxes, the screenshots' and images' order, Jon's steps), `CHANGELOG.md`
  (1.0.0), `hybridx-link/docs/STORE_RELEASE.md` ("X Energy 1.0.0"), `WATCH_TEST.md` ("Gate SL5").

### Verified (here, 11 December 2026)

- The app and the glance built for the watch at `-DBUILD_VERSION=1.0.0` (the local recipe; a compile check), and the glance
  untagged as `XEnergyGlance_0.0.0-dev.uapp`.
- Both packagers with `--expect-version 1.0.0` pass; with 1.0.1, or on the 0.0.0-dev build, they refuse; without it the
  0.0.0-dev build packages as a dry run. The zips hold the `.uapp`, the manifest, the icon and the previews (8 and 4).
- `make_icons.py`: every other app's icons byte-identical. `store_images.py`: 680 text blocks, none under 4.5:1 or off a card;
  every other listing's images unchanged by this phase (five family cards and two of Streak's were already out of date; see
  STORE_RELEASE "X Energy 1.0.0").
- Every claim in the listing, the cards and the CHANGELOG against the app and the wellness rules (no "Body Battery", no
  "stress", no sleep stages, nothing diagnosed).

### The previews are Jon's real nights

They are the app on Jon's probe week, whose nights are all under the 8-hour need, so Last night reads "3h 06m short of need"
and the trends have gaps (the probe's nights without movement data). Real, not staged; a staged night would need a made-up
`minutes.bin`, which these previews have never used.

### Open before the tag

- **Gate SL5** (WATCH_TEST): the final build for a week beside the store's X apps, and Gate SL3's six questions.
- **UNA's answer on a full-time autostart service in the store** ("Questions for UNA", 6): worth asking before the upload.
- The tag `energy-v1.0.0` and the two uploads are Jon's (this session may not push tags).

## The sleep need in energy_now.json (21 December 2026, for Hybrid Clock F5)

Hybrid Clock's morning row sets last night's time asleep against the sleep need, which was only X Energy's setting. The
file now carries it as an optional `"need"` (minutes, 180 to 720; X Energy writes `mNeedMin`, 360 to 600), after `"ln"`.
The decoder looks keys up by name, so the glance, Streak and the activity apps ignore it; a bad value is dropped alone; the
longest file still fits `kEnergyNowMaxBytes` (the link's `TheLongestFileFits`). Nothing else in X Energy changed: its
goldens are unchanged, and `sim_run.sh` checks the need in the file it writes. Ships in 1.0.0 (not yet tagged). Hybrid
Clock NOTES "F5".

## SL6: what next for sleep (proposed 20 December 2026; for Jon to agree)

A review, after SL5, of what could improve the sleep figures, against the SDK as it now stands
(`sdk-v1.8.0`, `15b0306e`, and `main` to `1a27ae89`, 17 December 2026). Nothing here is built. It
comes after the `energy-v1.0.0` tag and starts in plan mode.

### What changed in the SDK

**`RR_INTERVAL` (0x44): beat-to-beat intervals, experimental.** Added on `main` by `8deff079`
(14 October 2026) with `SensorDataParserRrInterval.hpp` and host tests; its contract settled in
`1d284263` (12 December 2026). It is **in no tag**, `sdk-v1.8.0` included.
- One interval per frame: `RR_MS` (float ms), `SOURCE` (`HeartRateEx::Source`: 0 unknown, 1
  optical, 2 external strap) and `FLAGS` (bit 0 `DISCONTINUITY`, bit 1 `ARTIFACT_SUSPECT`).
- The frame's timestamp is the instant the interval ended, so a lost frame can be noticed. A
  non-finite or non-positive interval invalidates the whole frame.
- Intervals come **unfiltered**: cleaning out bad beats is the app's job (UNA's reasoning: DFA
  alpha1 depends on which correction is applied).
- Subscribing starts no sensor. Frames come only while a source that reports intervals is already
  running, such as a strap acquired with `RequestPrepare(HRM)`; receiving none is normal.
- Each `SOURCE` is its own series, and `DISCONTINUITY` applies within it. A producer marks the first
  interval of a series, and again after a reconnect.
- **"There is no firmware producer yet, so do not ship against it"** (`Docs/SensorsLayer.md`). A
  strap already sends the intervals in the notification the kernel decodes for its rate; a wrist
  producer is "under evaluation" (the commit message).
- `HEART_BEAT`, `PPG` and `SPO2` are unchanged: Gate SL0 found no handle for them on the watch.

This is what Gate SL0 found missing ("no beat-to-beat timing"), and why SL4 was dropped. It does
not bring SL4 back yet; it lets the consumer be written and tested now.

**Tooling in `sdk-v1.8.0`** (Race NOTES 5.35-5.37; our pin is still `sdk-v1.6.2`, and a bump is
Jon's decision):
- scripted headless simulator runs (`--script`, `--headless`, `--fs-root`, with `hr`, `battery`,
  `wrist` and button steps, screenshots, and an exit code when the LVGL pool runs out): a
  replacement for `capture_screens.sh`'s Xvfb, xdotool and ImageMagick;
- `una_watch.py` over USB (firmware 1.8.0, Developer mode on): `mem` gives the resident service's
  real heap and stack figures, `log` and `run` could script `WATCH_TEST.md`. Its cautions are in
  Race's NOTES (an injected `hr` reaches the watch's own record; switch Developer off afterwards).

### The proposal

**1. Reference nights (first, and the biggest lever).** Gate SL0's "a few nights against the
Garmin or a diary" never happened, and SL1's rules were tuned on the probe nights alone.
- Five to seven nights with X Energy and a reference (the Garmin's sleep, or a written diary of
  lights out, waking and getting up), kept as fixtures with Jon's consent, as the probe week is.
- A report per night: onset, wake, time asleep, awake in the night, against the reference.
- No rule changes before this; each change after it is held to these nights and the two weeks we
  have (the goldens).

**2. The sleep rules, refined on those nights** (the published-or-ours table in "SL1" kept true):
- **The early wakes.** Three of Gate SL2's five nights ended at 05:00, 05:00 and 04:56
  (`golden/app_week_1.md`), and 6 December has 163 minutes awake at 66 % efficiency. Find out
  whether that is Jon's sleep or a rule ending the window early.
- **Lying awake but still.** Motion alone finds little of it (Cole-Kripke's specificity 0.33,
  Marino 2013). Try counting still minutes in the window as awake when good heart rate sits well
  above the night's sleeping level; keep it only if the reference nights agree.
- **The night's window.** Compare ours (30-minute stretches 80 % still) with HDCZA's
  (van Hees 2018: a threshold from the wearer's own angle changes, a percentile times a factor).
  Its parameters could not be fetched during SL1; with web access now, fetch and compare.
- **The 40 bpm floor.** Check in the fixtures whether `HEART_RATE_EX`'s raw optical rate is
  floored too; compare our resting rate with `HEART_RATE_METRICS_DAILY`'s; ask UNA (question 10).

**3. Readiness.**
- The night's temperature against its 14-day normal is already kept (`Baselines`) but not used.
  Offer it as a small part of readiness, as a change from normal only: never an illness claim.
- Sleep debt led most mornings (SL1's question 4, Gate SL2's table). Let Jon say whether debt
  should weigh less, or the need be set lower, before any change.

**4. An HRV consumer in the core, behind a switch** (ready for `RR_INTERVAL`, shipping nothing):
- pure and host-tested: series kept apart by `SOURCE`, restarted at every `DISCONTINUITY` or a
  lost frame (from the timestamps), bad beats cleaned out by a stated published rule, then RMSSD
  (and ln RMSSD) over settled sleep, against a 7-day normal, shown as a trend over days, never
  one night against the last (the WHOOP finding, "Heart and body" #14);
- tested on made-up series and, when a strap producer exists, on a recorded strap night;
- then, by steps, each with its own gate:
  - **strap first:** a two-minute morning HRV check with a strap (nobody sleeps in one);
  - **wrist next**, only if UNA ships an optical producer: overnight HRV, HRV in readiness and in
    how Energy charges (the old SL4);
- the wellness rules stand: no stress or illness claims from HRV, no sleep stages.
- It cannot ship until a tag carries the type and firmware produces it; the core can be written
  against the parser header from `main`.

**5. Smaller extras, each Jon's call:** an optional "going to bed" press (gives time to fall
asleep, #3); the smart alarm (#9); scripted simulator nights once the pin is bumped.

### For Jon to decide

1. Agree SL6 as above, after the tag, starting with the reference nights.
2. Which reference: the Garmin (if you still wear it), a diary, or both.
3. Bump `UNA_SDK_REF` to `sdk-v1.8.0` for the tooling (Race NOTES 5.35-5.37), or wait for the tag
   that carries `RR_INTERVAL`.
4. Send UNA questions 9 and 10 ("Questions for UNA") with question 6 before the upload.
