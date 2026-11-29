# X Clock: notes

A watch face for the UNA Watch that shows the HybridX family's data. **Phase F0 (the Clock Probe) has run on
Jon's watch for three days and its main questions are answered (below); the wrist's battery cost is not settled**;
no face has been designed or built yet. Read this at the start of each X Clock
phase, and work only on that phase.

- Probe steps for Jon: `PROBE.md`.
- The concept, shown to Jon on 26 November 2026 (a private page, 64-colour mock-up with ten states and the
  rule list): https://claude.ai/artifact/UyshHJqNEqoQuHCBsqEqjf. It is a concept, not a decision.

## Phases

| Phase | Work | Status |
|---|---|---|
| F0 | The Clock Probe: what a Clockface-type app can do on the watch | **Done on Jon's watch (27 to 29 November): see "Gate F0: results".** Open: the wrist subscription's cost, and the colours. |
| F1 | The pure core: the face's mood rules, the week view, host tests | After F0 |
| F2 | The face: rim, time, simulator captures, a text-fit audit | After F1 |
| F3 | On Jon's wrist: a week of wear, the wrist subscription's battery cost | After F2 |
| F4 | The store listing | After F3 |

## Jon's wish list (27 November 2026)

What he wants the face to be able to show. Not designed yet; the probe collects what is needed to decide.

1. **VO2max progression.** X Run writes `../SharedData/HybridX/vo2max.json` (version 2: `vo2maxX10`, `runs`,
   `utc`, `beforeX10`, `trend[]`, up to ten runs). The probe reads it with a copy of Run's own glance
   reader (`RunVo2::Glance::makeView`) and draws the trend as bars.
2. **What is planned for today, if X Training is installed.** X Training writes `training_today.json`
   (`TodayFile`): the plan's days from this Monday for 14 days, with each day's `what` and `pace` already
   worded for display. "Installed" can only mean that the file exists with `plan` not 0: a face cannot see
   another app's folder (see "Known" below). The probe reads it with a copy of X Training's own reader.
3. **A ring of seven segments round the face, each filling in for that day's activity level, graded in
   colour from none to low to high.**
   - **"Activity level" is not defined yet, and it is the one real decision.** Three readings:
     1. the family's **training load** per day (`act_*.json`, the eighth number of each entry, Edwards'
        TRIMP; available for the past seven days now, only from our own apps);
     2. the watch's **all-day activity** (steps, active minutes, floors): only today's value is available,
        so a face must record each day itself, from the day it first runs;
     3. a blend.
   - The probe draws a **draft ring from (1)** with a placeholder grading (`ActivityLevel.hpp`: low from 1
     point, high from 100; a session with no heart-rate load counts two points a minute) and **logs (2)**
     every hour in `days.csv`, so the real figures choose the thresholds.
   - Not asked of Jon yet: decide after he has seen both.

## Known before the probe (so it does not repeat them)

- **A face is a TouchGFX app in every SDK example.** It has one screen, no buttons (the kernel owns them),
  no touch. The kernel lists every app of `APP_TYPE Clockface` at boot (`Docs/writing-a-clockface.md`).
  Whether an **LVGL** face is accepted is not documented. That is the probe's first question, and it is why the
  probe is itself an LVGL Clockface.
- **Only `../SharedData/...` is reachable** from an app on the watch; sibling app folders, `..` and absolute
  paths are not (Streak NOTES, Gate 0). `IDirectory::open()` on a missing path may report success, so `exist()`
  comes first. Listing `..` goes to a different volume. Whether **listing `../SharedData`** works is not shown
  (the family reads by fixed name, never by listing); the probe tries.
- **The shipped faces write no files** (`ClockfaceAnalogue`, `Peak` say so). Whether a face can read or write
  at all is unproven, though its service gets the same `Kernel` with `fs`.
- **Daily sensors give no history.** `STEP_COUNTER_DAILY`, `ACTIVITY_TIME_DAILY` and `FLOOR_COUNTER_DAILY`
  give today's value on connect and then on a change (Energy NOTES, Gate SL0 first look).
- **`WRIST_MOTION` is proven in an app** (X Sauna's backlight) and sent nothing in ten still minutes (the
  Energy Probe): it fires on a real raise. A face gets no screen-on signal (`Docs/service-lifecycle.md`
  section 6), so a motion event may be its only way to know the wrist rose. Its battery cost is unknown.
- **A suspended GUI keeps its RAM, and a launch that does not fit fails** rather than evicting anything
  (`Docs/service-lifecycle.md` section 8). The SDK has no free-memory call, so this can only be tested by
  opening the big apps with the face resident (PROBE.md, test B).
- **AppConfig reaches an app through the phone and the store.** A probe installed over USB cannot test it, so
  it is left for the first store-listed build.
- **The display is an LCD with a PWM backlight** (`Docs/architecture-deep-dive.md`): assumed that dark pixels
  save no power. Not measured.
- **A face's service must leave** when its GUI goes (`COMMAND_APP_NOTIF_GUI_STOP`) or after a five second
  grace if none comes up. So the probe stops logging when the user chooses another face.

## What the probe is

`Tools/Probe` (started from the Energy Probe's layout, `x-energy/Tools/Probe`). **App name `ClockProbe`**
("Clock Probe" on the watch), `APP_TYPE Clockface`, version 0.1.0, development APP_ID `D3D9144125A884DD`
(first 16 hex of md5("ClockProbe")); not autostarted. A throwaway tool, never for the store.

- **Service** (`Software/Libs/App`): reads the clock once a turn and sizes its wait from it; on start, on each
  GUI resume (30 s apart at most) and every hour it **scans** the shared folder. It lists `../SharedData` and
  `../SharedData/HybridX`, asks after twelve known files by exact name, hands each to the family's own reader,
  and keeps the full text of a scan only when something changed (a signature of each file's size and time).
  It listens for wrist raises and gestures when the day's mode says so, keeps the GUI's tick reports, reads
  the battery gauge every minute, and writes the watch's day figures once an hour. It sends the screen
  **snapshots** (never deltas: the GUI's queue holds ten and is drained only while on screen).
- **GUI** (`Software/Apps/LVGL-GUI`): one screen, no buttons. A ring of seven `SDK::LVGL::Draw::arc`s on the
  rim (Monday at twelve o'clock; the SDK's arc helper takes the 12-o'clock-clockwise angles the TouchGFX faces
  use), the time, seven rows with a light each, and the VO2max trend as bars. It counts frames with a 1 ms
  LVGL timer (one firing per kernel tick) and reports to the service every 50, and at each resume and suspend.
- **Pure core** (`Software/Libs/Core`, host-tested): `FileProbe` and `Scan` (what the file system says, step by
  step), `WeekView`, `ActivityLevel`, `WristLog`, `FrameWatch`, `WristMode`, `ProbeState`, and `ProbeText` (every
  log row and screen line, integers only). `KnownFiles` is the list of paths.
- **Copies of the family's readers**, byte for byte, checked in CI: `Libs/Link` (`hybridx-link`, by
  `check-link-copies.sh`), `Libs/Training` (X Training's `TodayFile`, `Date`, `PlanTypes`) and `Libs/Vo2` (Run's
  `GlanceView`, `Vo2Config`, `Vo2WindowConfig`) by `x-clock/Utilities/check-copies.sh`. Streak's in-memory
  directory tree for the host tests (`TreeFileSystem`) is a copy too.
- **Not read for content:** `weighins.csv` (X Weigh-in's log), `streak.json` (Streak's state) and `stride.json`
  (the SDK's) are asked about for size and age only; a host test fails if any is ever opened. The watch's
  height and weight are never logged.

### The wrist mode

To measure what listening for a wrist raise costs, the probe subscribes `WRIST_MOTION` and
`GESTURE_RECOGNITION` on days with an even day number and not on odd ones, and reads the battery gauge every
minute (current in hundredths of a milliamp: the whole watch averages about 0.55 mA, Energy NOTES). A
`mode.txt` beside the probe (`on`, `off` or `auto`) pins it. The minute row says which mode it was.

### The logs (`Apps/ClockProbe/Logs`)

| File | Holds |
|---|---|
| `events.csv` | start, stop, the GUI's resume and suspend, every wrist raise (with how long since the GUI last resumed and last reported), gestures, charging, the watch's settings, each scan's one line, failures |
| `scan_<date>.txt` | the listing of both folders, each file's line (exists, size, stamp, read, verdict) and **its real content**, whenever something changed |
| `min_<date>.csv` | a row a minute: the mode, the battery gauge, today's steps / active minutes / floors, the wrist and gesture counts, the GUI's reports, rate and longest gap, resumes, suspends |
| `days.csv` | the watch's day figures once an hour: the history the ring needs |
| `state.txt` | how many times the service has started |

`docs/experiments/probe_report.py <Logs>` turns them into the answers.

## Verified (27 November 2026, in the container)

- **Host tests: 71 pass** (`x-clock/build-tests/x-clock-host-tests`), with the family's real writers making
  the fixtures and the family's real readers parsing them: the scan of a whole pretend watch, of an empty one,
  of one with a corrupt file, the privacy rule (nothing private opened), the week view across time zones and
  week edges, every log row and screen line, and the wrap of the tick clock.
- **A real finding from the tests:** X Training's own reader refuses a `training_today.json` whose rest days
  have `runWeek` 0 (it wants 1 to 255 on every row). My first fixture was wrong, the reader was right.
- **Another:** Run's `makeView` returns false for a valid version 2 file with `runs` 0 (no runs yet), so "no
  runs yet" and "bad file" cannot be told apart from it. The probe's row says "VO2: no data" for both; the
  dump shows the real text.
- **Simulator, five pretend watches** (`docs/experiments/sim_probe.sh [full|noplan|none|bad|empty]`; the
  pretend files come from `make_family`, in the real format, dated to the machine's clock): all checks pass.
  The full watch finds eleven of the twelve known files (the pretend watch has no `streak.json`) and parses the nine it reads, lists both folders, never opens `weighins.csv`, logs three key-press
  raises with their timing, writes a minute row (mode, battery, 9.9 frames a second, 5 s longest gap) and a clean
  stop. A watch with no files, with no HybridX folder, and with every file unreadable are told apart on the
  screen (red, amber, grey) and in the log. Screens: `docs/screens/f0-*.png`.
- **Text fit:** `docs/experiments/audit.py` measures every row's worst case with the real Poppins 14 glyph
  advances against the disc: all fit. It found two real faults, both fixed: a plan line over 20 characters
  reached the ring, and I had allowed twelve VO2max bars where X Run keeps ten.
- **Watch compile** (Ubuntu's `arm-none-eabi-gcc` with syscall stubs: a **compile check, never to go on a
  watch**): the service and GUI link and the package builds, `ClockProbe_0.1.0.uapp` 203 KB. Memory (what
  `arm-none-eabi-size` says; the stack is extra): **GUI 164 KB code, 0.9 KB data, 139 KB working memory,
  plus its 24 KB stack; service 32 KB code, 0.7 KB data, 36 KB working memory, plus its 10 KB stack.** About
  210 KB of RAM while the face is loaded. That is the figure test B (PROBE.md) puts against the big apps.
  The LVGL pool, the 57.6 KB frame and the stripe are most of the GUI's.
- **CI** builds it (`clock-probe`), copies it into `watch-apps`, runs the host tests and the audit, and
  checks the copies.

## Gate F0: first look on Jon's watch (27 November 2026)

Jon installed the CI build and sent one photo of the screen (09:25, the first install). What it shows,
and how sure that makes it:

| Question | The photo | Sure? |
|---|---|---|
| 1. Does an LVGL face install, get listed and draw? | **Yes.** It was chosen as the face and the whole screen drew, ring included | Yes |
| 2. Can a face read the shared folder? | **Yes.** `Files 11 of 12`, a green light (nothing found unreadable) | Yes; which one is missing is in the scan dump |
| 2. Can a face list it? | **Yes.** `List ok 4 + 24`: `../SharedData` has 4 entries and `../SharedData/HybridX` has **24**, twice our twelve known names. The family's rule "never list" was a precaution; from a face, listing works. The dump names all 24 (backup and temporary copies, and anything else there) | Yes |
| 3. Can a face write its own folder? | **Yes.** `Log write ok` | Yes |
| 4. Does a wrist raise reach a face? | `Wrist 1, 0s ago`: **one raise was heard**, at the moment of the photo | Once; the log has the timing against the GUI's resume |
| 4. Is the GUI ticked? | `Ticks 10.0/s, R2`: **10 frames a second** while on screen, resumed twice | While on screen only; the minute rows say what the dark screen does |
| Wish 1: VO2max progression | `VO2 49.7 (+1.2)` with the trend as bars: **the real figure, change and trend read correctly** | Yes |
| Wish 2: today's plan | `85 min`: X Training's file gave today's `what` and no pace | Yes |

- **The plan line needs its kind.** `what` is just `85 min` here. `training_today.json` rows also carry
  `kind` (X Training's `Kind`: Easy, Long, Tempo, Intervals...), which the probe does not show. The face should
  map it to a word ("Long run, 85 min"), as the concept's headline did. Note for F1.
- **Colours, open.** In the photo everything has a blue-violet cast: the white text is lavender, the green
  lights are pale blue, the "none" segments (dark grey in the design) are mid blue, and the VO2max bars (teal)
  are bright blue. It may be the camera and the backlight, not the panel. The three days with sessions look
  the same colour, so **amber (low) and yellow (high) cannot be told apart in this photo**, which matters for
  a ring graded by colour. To settle: a photo of X Streak (lime and teal) in the same light, and the logs, which
  show each day's real load. If low and high really look alike on the panel, the ring should be graded by
  brightness (dark, mid, bright), not by hue.
- **Layout is fine on the real face.** The text sits clear of the ring and the rim segments are crisp. The
  right of the face is empty because the rows are left-aligned: a probe, not a design.

Still to come from the logs: the wrist timing and how many raises, whether the GUI is ticked with the screen
dark, the battery cost by mode, the real contents of every family file, the full listing, and the daily figures.
The memory test (the big apps with the face resident) is Jon's, from PROBE.md step B.

## Gate F0: results from Jon's logs (27 to 29 November 2026)

Three days of logs (1,412 events, 3,235 minute rows, 54 hourly rows, 308 scans), from Friday 09:25 to Sunday
19:11, over a long outdoor run, a 97-minute workout, a flat battery and a recharge. `probe_report.py` makes the
tables; the analysis below was checked by hand. **Confidence is marked: "seen" means the log shows it directly.**

### The answers

| Question | Answer |
|---|---|
| An LVGL face installs, is listed and draws | **Yes** (seen) |
| A face can write its own folder | **Yes** (seen): about 350 KB over three days |
| A face can read `../SharedData/HybridX` | **Yes** (seen): 11 of 12 known files, all accepted by the family's own readers. The twelfth is `act_race.json`: no Race session has been saved |
| A face can list `../SharedData` and `../SharedData/HybridX` | **Yes** (seen), 4 and 25 entries |
| The GUI is ticked while the screen is dark | **Yes** (seen): 10 frames a second, and **717 of 720 minutes between 00:00 and 06:00 ticked the whole minute**. A face runs its GUI loop all the time, backlight or not |
| `WRIST_MOTION` reaches a face | **Yes** (seen), but it is **arm movement, not "raise to look"**: 236 events on Friday and 237 on Sunday, about 14 an hour awake and 9 an hour asleep (46 between 00:00 and 06:00). Median gap 58 s, 22% more than five minutes after the last: it comes in bursts |
| `GESTURE_RECOGNITION` | **Does not connect** (seen) |
| The daily sensors and `BATTERY_METRICS` connect for a face | **Yes** (seen) |
| The wrist subscription's battery cost | **No cost seen, not excluded** (see "Battery") |
| A resident face stops the big apps opening | **Not seen**: no app failed to open that the logs show (Jon to confirm). But the face itself was **stopped once** (see "Lifecycle") |

### What the shared folder holds (the real contents are in the scan dumps)

- `HybridX/` has **25 entries**, twice our twelve names: each family file's `.bak`, `training_vo2_0..2.json`,
  `trail_vo2_0.json`, `weighin_units.txt`, and two **4,096-byte `._vo2max.json` / `._stride.json` files** (macOS
  resource forks, made when files were copied to the watch from a Mac). `../SharedData` itself holds `stride.json`,
  `._stride.json` and **`focus.json` (157 bytes), which is not ours**: Jon to say which app writes it.
  A face that lists must skip `._*`, `.bak` and anything it does not know; reading by fixed name, as the family does,
  is simpler and is what the face should do. The listing is for diagnostics.
- **Ride's file has rows of seven numbers** (no load, the older format), which the reader takes as load 0.
  Run's first two entries are only 12 and 15 seconds long.
- **`training_today.json` is as documented**, `plan` 2 (half marathon, 12 weeks). Rows carry `kind`, `status`, `what`
  and `pace`. **The kinds seen map to words** (X Training's `Kind`): 2 easy with strides, 3 long, 5 tempo, 6 cruise
  intervals, 7 intervals, 9 hills, 13 5K time trial, 0 rest. **A long run has no pace** (`"85 min"`, `""`), and the
  face should say the kind: "Long run, 85 min". Friday's row had `status` 2 (part done; the run recorded 81 of the planned 85 minutes).
- `vo2max.json`: `vo2maxX10` 497, four runs, trend `[452,479,485,497]`; it became 49.7 (+1.2) after Friday's run.
- `streak_now.json` carries Streak's weekly goal and its load window `lw` (14 daily loads), as documented.

### Lifecycle (seen)

- **The face's service was stopped (`COMMAND_APP_STOP`) at Fri 13:56:07, 19 seconds before X Training's outdoor
  run began recording, and restarted by itself at 15:29:01**, after the run was saved (15:25) and the app closed. 94 minutes
  of no log. The GUI's resume and suspend before and after were normal. **The same did not happen** during Saturday's
  97-minute X Workout (07:31 to 09:09) or Sunday's two long app stretches: there the service kept running and the
  GUI got no ticks (zero-tick minutes), as designed. So the kernel does not simply stop a face for every activity.
  **Why it stopped is not known**; memory for an outdoor activity is the first suspect (the outdoor run is the only
  one with GPS that we know of; Jon to say which apps ran in each stretch). For the face: it can be stopped and
  restarted by the kernel at any time, so it must not depend on anything but the shared files and the clock.
- It **restarted by itself** after that run and after the flat-battery reboot. After USB (Sunday 19:11 the log ends)
  is not yet known: the next logs will say.
- **A probe flaw:** `gui_resume` and `gui_suspend` are logged together, in that order, when the face comes back from
  an app, because a GUI that is not ticked handles its flags only on its first tick. Their order and timing mean
  nothing; the minute rows' tick counts are the reliable signal. Not worth fixing.
- **A scan on every resume** (251 of 308) is harmless (a few milliseconds, files opened one at a time) but the face
  should debounce: the signature changed only seven times in three days.

### Battery (the most careful part; read the caveat)

- **What the long run cost:** 54% to 31% in 94 minutes (about 28 mAh, 18 mA on average). With the day starting at
  56% and several short stretches away from the face that evening (the zero-tick minutes), that is most of why the battery was at 6% by Saturday 07:00 and ran flat at
  15:40. The face is not shown to be the cause.
- **Quiet minutes** (face in front all minute, no steps, not charging): median discharge **0.63 mA** either way;
  mean 1.15 mA with the wrist subscription on (1,415 minutes) and 1.11 mA off (939). **On minus off: +0.04 mA, 95%
  interval -0.41 to +0.47 mA** (resampled by hour). Overnight means: 0.79 mA on (Sunday), 0.72 mA off (Saturday).
  Whole watch, face ticking at 10 Hz all night, wrist events and a scan an hour: under 0.8 mA.
- **The gauge's remaining-capacity counter disagrees**: it fell 0.30 mA-equivalent on the off night and 2.71 on the
  on night. **It is not reliable**: before the flat it read about 123 mAh for a full battery; after the full charge it
  read **215 mAh at "100%"** and fell about 3 mAh an hour for a day, while the percent stayed 100. The percent itself
  is voltage-based: it climbed from 86% to 100% on Sunday between 11:00 and 13:00 with no charging. So the
  difference in the counter is almost certainly the gauge recovering from a flat-to-full cycle, not the wrist.
- **Verdict:** no cost seen; a cost under about 0.5 mA is not excluded (about as much as the night baseline).
  A decisive test would alternate the subscription hour by hour within one night, so nothing else changes. It is
  only worth building if the face wants wrist events at all, which the always-ticking GUI makes optional.
- For X Energy's notes: the gauge's mAh is unreliable around a full charge, and its battery is not 132 mAh by this
  evidence (123 mAh before the flat, then a re-learn).

### The watch's own daily figures

- Friday 18,182 steps, 128 active minutes, 19 floors; Saturday 4,816, 62, 6 (the flat battery lost two hours);
  Sunday to 19:00 14,576, 104, 4.
- **The three counters roll over differently.** At midnight steps go to 0, but active minutes and floors keep
  yesterday's value until their first change (hour 0 of Saturday: 0 steps, 128 active minutes, 21 floors, then 0 and 0
  an hour later). **The face must do its own midnight rollover**, not trust a figure of unknown age.
- Steps survive a reboot.

### The activity-level decision (needs Jon)

Training load per day from the family's files, against the watch's own figures:

| Day | Family sessions | Load | Steps | Active min |
|---|---|---|---|---|
| Mon 23 | 5 (4 workouts, a run) | 221 | not recorded | |
| Tue 24 | a trail run, 35 min | 116 | | |
| Wed 25 | a training run, 50 min | 180 | | |
| Thu 26 | none | 0 | | |
| Fri 27 | a training run, 81 min | 286 | 18,182 | 128 |
| Sat 28 | a workout, 97 min (HR 91) | 58 | 4,816 | 62 |
| Sun 29 | **not known**: two Sunday scans saw a change (09:00 and 10:38), but `scan_20261129.txt` was not sent | | 14,576 (to 19:00) | 104 |

- Seventeen days in the files have a session. Sorted loads: 32, 43, 58, 74, 84, 85, 106, 116, 127, 137, 140,
  180, 184, 184, 221, 286, 292. **Median 127, terciles 85 and 140.** The placeholder threshold of 100 would call 11 of
  17 days "high"; about 140 to 150 calls 6 of 17 high, a better spread. Streak's fitness today is about 46, so a
  **relative scale** (high is about three times fitness) would also move as you get fitter.
- Saturday shows why the choice matters: a 97-minute low-intensity workout is a low training load (58) but 62 active
  minutes. Decide: training load (what the family measures), all-day activity (what the watch measures), or both.

### Still to ask Jon

1. Which app was running in each no-tick stretch (Sat 07:33 to 09:09, Sun 08:45 to 10:38, Sun 17:45 to 19:11) and
   in Friday's run: does an outdoor GPS app stop the face?
2. Did any app fail to open or open slowly?
3. On days the wrist was on: did the screen light by itself on a raise, and was the time already right?
4. `scan_20261129.txt`, and whether the probe came back by itself after USB.
5. Which app writes `focus.json` in `../SharedData`?

## Not verified (before the logs came back; now mostly answered, see "Gate F0: results")

Everything that needed the watch:
- that the face appears in Settings, Watch Face and draws;
- that a face may read `../SharedData/` and write its own folder, and what listing returns;
- that a wrist raise reaches it, and whether the face is ticked while the screen is dark;
- that `BATTERY_METRICS`, the daily sensors and the gesture sensor connect for a face (the simulator has none
  of them, so those connections log as failed there);
- the battery cost of listening for the wrist;
- whether the big apps still open with it resident;
- that refresh-on-resume works (the face re-reads on a resume: the SDK's pattern for a face, never run here
  with real saves).

## Decisions and open questions

- **Name.** The probe is "Clock Probe". The face's name is Jon's: "X Clock" was used in the concept, "X Face"
  is shorter. Not decided.
- **Toolkit.** LVGL, as the family. If the probe does not run as a face, the fallback is TouchGFX from the SDK's
  Retro example, which needs Jon's Windows Designer. Decide only if F0 fails.
- **Activity level.** See the wish list. Decide after F0's logs.
- **Which of the concept's moods ship.** Decide at F1.

## Design notes kept for F1 and F2

- **Refresh on the resume edge.** The family writes its files only when an activity is saved, which ends with
  leaving the app, which resumes the face. So the face needs no timer to stay current: re-read on resume and at
  midnight. The probe's GUI asks the service to resend everything on each resume, as `Docs/writing-a-clockface.md`
  requires.
- **Reuse the family's readers, not new ones.** F1 builds on the copies the probe already holds.
- **Never subscribe to what the face does not draw.** A `HEART_RATE` subscription keeps the optical sensor
  powered; the probe takes none.
