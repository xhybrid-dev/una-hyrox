# HybridX Activity Link

The way our activity apps tell HybridX Streak what you did. Each app leaves a
small summary in the watch's shared folder; Streak reads them. Built so a bike
or workout app can join later without touching Streak.

**Status.** Phases 1 (the format, the shared code and its host tests), 2 (Run
writes its summary), 3 (Streak reads the summaries, in the app and the glance) and
4 for Race and Trail (each writes its summary) are built and checked in the simulator,
together as well as one at a time ("Family check"). Nothing has run on a watch yet: that
is Jon's test, below.

**Who is in the family.** Writers: HybridX Run (`act_run.json`), HybridX Race
(`act_race.json`), HybridX Trail (`act_trail.json`), HybridX Ride (`act_ride.json`), HybridX
Workout (`act_workout.json`) and X Training (`act_training.json`, from 15 November 2026, its TP4).
Reader: HybridX Streak (the app and its glance). Not in it: X Sauna (Jon, 27 October 2026: its sessions stay out of the
shared data and the streak count), and the apps that record no activity (X Weigh-in,
Knitting, Trail Quest).

## Why it exists

Streak counts every activity the watch records, but on a real watch it cannot
read other apps' `Activity/` folders: the firmware lets an app open
`../SharedData/...` and nothing else (Streak NOTES, Gate 0), and the UNA phone
app deletes each `.fit` after a sync. So the apps tell Streak themselves, through
the one folder that is open. This is Streak PLAN §3 option B.

**What it does not do.** It counts our own apps only. UNA's built-in Running,
Walking and the rest still cannot be counted until UNA gives apps a way to see
them (draft request: `hybridx-streak/docs/UNA_ACTIVITY_REQUEST.md`, not sent).

## The rules

1. **One file per app, and that app is its only writer.** The SharedData folder
   has no locking, and a failed `open()` cannot tell "missing" from "another app
   has it". Single writers cannot corrupt each other. (The Run link and Streak's
   public file follow the same rule.)
2. **Fixed file names.** Listing the shared folder is not shown to work, so the
   reader opens the names in `kSlotPaths`, and never lists.
3. **Written only for an activity that was saved.** After the app's `.fit` has
   closed successfully. Not on discard, not for an empty session, not if the file
   failed to close.
4. **Never in the way.** A failure to write the summary is logged as a warning.
   It must never change whether the activity is saved.
5. **Integers only, none negative.** The SDK's JSON writer misprints signed 32-bit
   values on the host (`%ld`). The time-zone offset is stored 1440 higher.

## The file

`../SharedData/HybridX/act_<slot>.json`, written with the app's `SafeFile`
(`.tmp`, then `.bak`, then the file). The last 16 activities, oldest first:

```
{"v":1,"app":"HybridXRun","a":[[1791980037,1500,2700,5400,152,171,1,39],...]}
```

| Field | Meaning |
|---|---|
| `v` | Version, 1. A reader refuses any other. |
| `app` | The app's folder name (1 to 15 characters of `A-Z a-z 0-9 _ -`). Streak hashes it into the same key its folder scan uses, so one activity seen both ways counts once. |
| `a[i][0]` | Start, UTC seconds. At least 1 January 2020. |
| `a[i][1]` | Time-zone offset in minutes at the start, **plus 1440** (UTC-12 to UTC+14). |
| `a[i][2]` | Timer time in seconds (up to 48 hours). This is what Streak counts. |
| `a[i][3]` | Distance in metres, 0 if none (up to 1000 km). |
| `a[i][4]`, `[5]` | Average and maximum heart rate, 0 if none. Average is never above the maximum. |
| `a[i][6]` | Sport: 1 run, 2 ride, 3 walk, 4 strength, 5 workout, 6 hybrid, 7 row, 9 other. Our codes, not FIT's. An unknown code reads as other. One app may write more than one: HybridX Workout writes 4 for strength, 6 for a circuit and 5 for the rest (Workout NOTES "W2"). |
| `a[i][7]` | **Training load** (2 November 2026; `TrainingLoad.hpp`): Edwards' TRIMP, the minutes in each of the watch's heart-rate zones weighted 1 to 5, 0 if there is no heart rate. **Optional:** a row of seven, from an app not yet updated, reads as load 0. Up to 65535. |

Local start (what Streak's dedupe uses) is `startUtc + (a[i][1] - 1440) * 60`.

The reader checks every value, because the SDK's reader does not. A file that is
missing, malformed, from another version or holds more than 16 entries reads as
nothing. One bad entry is skipped and counted; the rest are kept. The worst case
file is about 810 bytes (`kMaxBytes` is 1024).

**Why the load is not a new version.** A reader of version 1 asks for each row's numbers
by index (`a[i][0]` to `a[i][6]`), so an eighth is simply not asked for: a Streak that
predates it still reads every file. Bumping `v` to 2 would have made every such reader
read nothing. So the version stays 1, the writer always writes eight, and the reader takes
a missing eighth as "no load". The same rule applies to any later optional number: add it
at the end, and make its absence mean "none".

Distance and heart rate are carried for later; Streak ignores them today, so
the link does not change Streak's saved state.

## The code

`hybridx-link/Software/Libs/Link/` is the original (`HybridXLink` namespace). It
has no file I/O: it turns an entry into text and back, keeps the list, and holds
the table of file names. Each app keeps a byte-identical copy in its own
`Software/Libs/Link/`, and `Utilities/check-link-copies.sh` (run by CI) fails if a
copy has drifted. Change the original, then run it with `--sync`.

- `append(oldText, oldLen, app, entry, buf, cap)`: what an app calls. It parses the
  existing file (a bad one starts a fresh list), inserts the entry by start time,
  keeps the newest 16 and writes the new text. The app reads the old file and
  writes the new one with its own `SafeFile`.
- `decode(text, len, file)`: what Streak calls for each file.
- `makeEntry(...)`: an entry from an app's float totals, rounded and bounded (NaN or
  negative becomes 0, the average never above the maximum). A bad start still fails
  `valid()`, so it is not written.
- `calendarSeconds(y, m, d, h, mi, s)` and `tzOffsetMinutes(utc, localSeconds)`: the
  zone offset from the UTC start and the kernel's broken-down local time of it.
- `LoadHistory.hpp` and `LoadFormText.hpp` (header-only): Streak's training load model and its
  words, here since Streak's S10 (23 November 2026) so every app works out form as Streak does
  ("Form after a save", below). They keep Streak's namespace. `LoadFormText.hpp` was Streak's
  `FormText.hpp`, renamed because X Run and X Training have a `FormText.hpp` of their own.
- `EnergyNow.hpp` (X Energy's SL3, 11 December 2026): the codec for X Energy's
  `energy_now.json`, and `EnergySession` with `energyAtStart`/`energyAtEnd`, the rule for the
  three Energy fields in each app's FIT file ("Energy in the FIT files", below).
- `kSlotPaths`: Run, Race, Trail, Ride, Workout, Training. Ride and Workout were reserved before
  their apps existed, so they work with a Streak that was already released. Training (X
  Training, 15 November 2026) came with a Streak release: an older Streak does not read it.

Host tests: `cmake -S hybridx-link/Tests/Host -B hybridx-link/build-tests &&
cmake --build hybridx-link/build-tests && hybridx-link/build-tests/hybridx-link-host-tests`.

## Adding an app

1. If its slot is not in `kSlotPaths` (not run, race, trail, ride, workout or training), add
   it to the end of `Slot` and the table, in the original, bump `kSlotCount` (the
   limit is `kMaxSlots`, 8), and release Streak. Otherwise skip this.
2. Add the app's `Software/Libs/Link` to `APPS` in `check-link-copies.sh` and run
   it with `--sync`. Add the sources to the app's `libs.cmake` and its host tests.
3. In the app's save path, after its `.fit` has closed successfully, build an
   `Entry` with `makeEntry` and call `append`. `Service::writeActivityLink` in
   `hybridx-run/Software/Libs/App/Sources/Service.cpp` is the model: keep the start
   the `.fit` is named from, read the old file (primary, else `.bak`), `append`, write
   with `SafeFile`, use heap buffers, and log a failure as a warning. Use the app's
   folder name as `app`.
4. Test it in the simulator, then on the watch (see "Checks on the watch").

## Phases

| Phase | Work | Status |
|---|---|---|
| 1 | The format, `hybridx-link`, host tests, copy check, CI | Done. Jon to review the format. |
| 2 | Run writes its summary | Done (simulator-checked; see Run NOTES, "Activity link") |
| 3 | Streak reads the summaries (app and glance) | Built (simulator-checked; see Streak NOTES, "Activity link"). Jon's watch test next. |
| 4 | Race, Trail, then the bike and workout apps, one at a time | Race, Trail, Workout and Ride done (simulator-checked; Race NOTES "Amendment — Race tells Streak", Trail NOTES "Activity link", Workout NOTES "W0", Ride NOTES section 5), and the family check passes with all five. X Training joined on 15 November 2026 with a sixth slot (its NOTES "TP4"). |

## The Streak line (28 October 2026)

After a save, Run, Race, Trail, Workout, Ride and X Training show "3 of 4 this week" and "8-week streak" on their Saved
screen, in amber, in place of "…has been saved". Streak's PLAN §9 had this for Race.

Streak only works its numbers out when it is opened. So:
- **Streak writes the summary.** Each time it saves, it also writes
  `../SharedData/HybridX/streak_now.json` (`StreakNow`, in this library). The file holds this
  week's first day, the goal (target, minimum minutes, scope, one per day, whether a change
  waits), the sessions counting, the days that have one, the streak before this week, and the
  `[appKey, localStart]` of every session Streak already has this week.
- **The app projects the line.** After writing its own summary, the app reads that file and
  every `act_*.json`, then adds what Streak has not seen, by Streak's own rules
  (`StreakModel::status`): whole minutes at or over the minimum, in scope (Sport → Kind, as
  `LinkReader` maps it), and a new day if one per day is on.
- **What it shows when:**
  - the same week: the count, target and streak;
  - the next week with last week met: the same, the streak carried on;
  - otherwise: only "N this week", because misses and shields are Streak's to decide when it
    opens;
  - with no summary (Streak not installed, or never opened): no line, and "…has been saved" as
    before.
- `appKey` (FNV-1a) moved into this library, so Streak and the apps cannot disagree on it.
  Streak's `ActivityScanner::appKey` now calls it.
- **In the apps:** `Service::sendStreakLine()` runs after `writeActivityLink`, and the
  `StreakLineUpd` message carries the two lines of text. The GUI keeps the line on screen for
  3.5 s, not 2.
- **Not on a treadmill run in Run:** its save finishes after the distance screen, by when the
  Saved screen has gone; the line is worked out and logged but not shown. Race shows it on its
  Saved screen rather than the Finished one, which is the same place as the other two.
- **Checked:**
  - host tests: 11 in `StreakNowTest`;
  - `family_check.sh` now opens Streak first, then saves Run, Race and Trail one after another.
    Their lines must read "1 of 7", "2 of 7", "3 of 7", and Streak must then count the same
    three. Passed on 28 October 2026;
  - screenshots in all three apps, with a summary holding a 7-week streak and 3 of 4 done:
    "4 of 4 this week, 8-week streak".

## Form after a save (23 November 2026; Streak NOTES "S10")

Jon's request: form and fitness in every activity, not only in Streak. After a save, each app's
Saved screen says where form now stands, under the session's load: "Load 52" then "Form now -18,
building" (Run, Race, Trail and X Training: a Regular 16 line between the load and the Streak line;
Workout and Ride: the load's own small label gains a second line, worded within 18 characters,
because that label sits low on the disc; the Streak line and the load move up 6 and 10 px).

- **Streak leaves its load window** in `streak_now.json`, two optional keys (version 1 still: a
  reader that predates them ignores them, and a file without them reads as before):
  - `at`: the local second of the save;
  - `lw`: `LoadHistory.hpp`'s `LoadState`, `[first day, first open day, fitness x100, fatigue
    x100, seeded, [14 daily loads]]`.
- **The app projects form** as it projects the line (`StreakProjector`): Streak's window, plus the
  load of every session in every summary that Streak has not counted (not in `k`, and either
  started after `at` or in Streak's week), replayed to today by Streak's own `LoadHistory`. The
  words are `formatFormNow` ("Form now +12, fresh"; at most 21 characters), via
  `formatStreakForm` (Workout and Ride pass 18: "Form +12, fresh"). No form while Streak is still
  learning (two weeks), or from a Streak that predates the window.
- **Limits**: a session Streak counted in its week beyond the 16 keys in `k`, or one still
  recording across Streak's save, can be counted twice or missed in the projection. Streak's own
  figures, on its next open, are always right. The projector keeps at most 32 new loads (a short
  list on the app's service stack).
- **In the apps**: `StreakLineUpd` gains `form[24]`; `Service::sendStreakLine()` fills it and logs
  `Streak form: "..."`; the GUI's model keeps it (`streakForm()`), and the Saved screen shows it
  with the load (only when there is a load, as the load itself).
- **Checked**: host tests (`StreakNowTest`, "StreakNowForm": the window round trip, an older file,
  a broken window, the widest file at 626 bytes of 896, form equal to Streak's model with the new
  sessions, what Streak counted not counted again, nothing while learning, the words' length); the
  family check (below) compares every app's form with a separate copy of the model; Workout's and
  Ride's text-fit audits measure their widest line ("Form +1000, steady"), and fail on the 21-character
  wording.

## Energy in the FIT files (11 December 2026; X Energy NOTES "SL3")

X Energy (a resident app) leaves `../SharedData/HybridX/energy_now.json`: Energy now, its state,
last night and this morning's readiness. It is the file's only writer, and rewrites it at least every
30 minutes while it runs, so a reader takes it only while it is fresh (45 minutes).

- **Each activity app** (Run, X Training, Race, Trail, Workout, Ride) reads it at the first timer
  start and at the stop (`Service::readEnergy()`, its own `SafeFile`, 192 bytes on the stack) and
  writes three **session** developer fields: `energy_start`, `energy_end`, `readiness` (UInt8, whole
  points; numbers 20, 21 and 22 in every app; 0xFF, FIT's invalid, without a fresh file). The UNA
  app should show each as a card ("Energy start", "Energy end", "Readiness"). X Run's parked run
  keeps its first start's figures in its journal (Run NOTES "Resume later").
- **Streak** reads it for Your numbers (an Energy row and, in the morning, a Readiness row).
- **Hybrid Clock** (F5, 21 December 2026) reads it with the family: an Energy gauge, last night on a morning, and TIME
  FOR REST when Energy is drained. For the night's shortfall the file carries an optional `"need"` (the sleep need,
  minutes, 180 to 720; X Energy's setting), which older readers ignore (Hybrid Clock NOTES "F5").
- The format, the write policy and the glance: X Energy NOTES "SL3".

## Family check (the simulator)

`hybridx-link/docs/experiments/family_check.sh [out-dir]` puts the whole family on one
pretend watch:
- X Training, Run, Race, Trail, Workout and Ride each record and save an activity in their own
  simulator, each from its own app folder (X Training: today's planned session, 400 s, from a
  pretend plan);
- all six share **one** `SharedData` folder (each app's `../SharedData` is a symlink
  to it, as on a watch every app's is the same folder);
- then X Run opens once more (for X Training's minutes), and Streak opens twice, from its own
  folder in the same tree.

Quick mode opens Streak first, so it leaves its `streak_now.json`, and then records the five
apps one after another; `LONG=1` records them at once. It checks, with the apps' real writers and
Streak's real reader:
1. each app left one entry, under its own name and sport;
2. each entry has its `.fit` session's start and timer time;
3. Streak's first open finds all five (`Summaries: 5 files, 5 entries, 5 new`);
4. its saved state counts each once (Run, Hybrid, Run, Workout, Ride);
5. the second open finds nothing new and still holds five.

And the training load (section "Training load", 3 November 2026):
6. each entry's 8th number is the Edwards load worked out again from its own `.fit`'s records
   (each record's heart rate in the watch's default zones, a second each; within a point or
   5 %, as the apps count their seconds slightly differently at the edges);
7. Streak's state keeps their sum on today (`"L"`), and the fitness, fatigue and form it shows
   for today are what a separate reference of Banister's model makes of it.
   Passed on 3 November 2026 (quick mode, 32 of 32): Run, Race and Trail 4 each, Ride 3,
   Workout's three 0 (the simulator's heart rate stayed below zone 1 there), each equal to its
   records' load; Streak's day 15, fitness 0.36, fatigue 2.14, form -1.78, as the reference.

And form (section "Form after a save", 23 November 2026): after Streak's first open, the script
puts a mature load window in its `streak_now.json`; each app's logged `Streak form:` must then be
what a separate copy of Streak's model makes of it plus the sessions saved so far (in quick mode,
each app in turn; with `LONG=1` only its shape).

And Energy (section "Energy in the FIT files", 11 December 2026): a pretend X Energy rewrites
`energy_now.json` every 20 s, its Energy falling a point a minute from 90, readiness 63. Each
`.fit`'s `energy_start` and `energy_end` must be within a point of the file's Energy at the
session's start and end, its `readiness` 63, and Streak's log must say it read them (fresh).

It also reports whether Trail left minutes for Run's VO2max (for information: the
simulator's heart rate is not steady running, so there are usually none), and checks X
Training's: its `training_vo2_*.json` names the `.fit`'s start, and X Run reads it once, its
`vo2.json` (version 5) keeping that start as its X Training mark.

- **Quick mode** (the default, about 20 minutes): about 80 s each (X Training 400 s, past X Run's
  5-minute warm-up), with Streak's minimum set to 0 minutes so the short sessions count.
- **`LONG=1`** (about 14 minutes): 11 minutes each, with Streak's default 10-minute
  minimum.
- `TREADMILL=1`: Run records a treadmill run (hybridx-run NOTES, "Treadmill"), which Streak
  must count as a Run like any other. Passed on 27 October 2026.
- `SHOTS=<dir>` saves Streak's screen after each open.

It needs the seven simulators built, Xvfb, xdotool and fitdecode. It prints a PASS/FAIL
table and exits non-zero on any FAIL. Run it after any change to a writer, the
library or Streak's reader. It runs by hand, not in CI: CI has no simulators.

HybridX Workout joined on 28 October 2026 (Workout NOTES "W0"): the quick mode passed with
four apps, the lines reading "1 of 7" to "4 of 7", and Streak counting the workout as Workout.

HybridX Ride joined on 30 October 2026 (Ride NOTES section 5): the quick mode passed with five
apps, the lines reading "1 of 7" to "5 of 7", and Streak counting the ride as Ride, once each
after the second open too. Streak itself needed no change.

Workout's kinds joined on 1 November 2026 (Workout NOTES "W2" and "The family draft"): Workout
saves three sessions in turn, a Free workout, a strength plan and a circuit, each set up through
its `settings.json` and driven by keys. The quick mode passed all 23 checks: Workout's summary
holds three entries with sports 5, 4 and 6, each the start and timer time of its own `.fit`; the
lines read "1 of 7" to "7 of 7", and the seventh, meeting the target, "1-week streak"; Streak's
first open found 7 new in the five files, the second none, and it counted the three Workout
sessions as Workout, Strength and Hybrid, once each.

X Training joined on 16 November 2026 (X Training NOTES "TP4"): the quick mode passed all 39
checks with six apps and eight sessions.
- **Streak lines:** "1 of 7" to "8 of 7"; the seventh, meeting the target (Streak's most is 7),
  and the eighth carry "1-week streak".
- **Streak:** it counted X Training's run as a Run, once.
- **X Run:** it read X Training's minutes once, behind its own mark.
- **Midnight:** a run that crosses midnight into a new week fails the checks that assume one day
  (the streak text, Streak's first day). Run it again within one day.

Earlier run (27 October 2026): every check passed in both modes. Streak showed 3 of its 7
dots after the first open, and the same after the second. In `LONG=1`, the 11-minute
sessions counted under Streak's default 10-minute minimum, and Trail also left
`trail_vo2_0.json` for Run's VO2max. Run recorded at the same time, so it had not yet
opened to read the file.

## Checks on the watch (the phase 3 gate: Jon's test)

**The whole family at once: `FAMILY_WATCH_TEST.md`** (1 November 2026). It installs every app
from one CI run and goes through a session of each kind, with the Saved screen and Streak's
toast to expect at each step, the files to copy off, a phone sync, and X Sauna staying out.
It covers everything below; the steps below are the first, smaller version (Run and Streak).

Nothing here has run on a watch yet. Install the CI builds of Run and Streak (and
Streak's glance if you use it), then:

1. Open Streak once, so it has a saved streak. (Its scan will find nothing: it
   cannot read other apps' folders. That is expected.)
2. Record a Run of at least Streak's minimum minutes (10 by default) and save it.
   A short one is fine for the test: set the minimum to 0 in Streak's settings.
3. Open Streak. This week's count should be up by one, and the toast should say
   "+1 Run". Open it again: the count must not go up a second time.
4. Over USB, `Apps/SharedData/HybridX/act_run.json` should exist and hold the run
   (about 36 bytes per run). Note the start time and the zone: `1440` stored is
   UTC, `1500` is UTC+1.
5. Record another Run and discard it. The file must not change.
6. If you have the glance, check it shows the new count after step 3.
7. Then the same with Trail (and Race if you have it): record and save a Trail run, open
   Streak, and look for "+1 Run" and `act_trail.json`. All the apps' sessions should be
   listed, each once.

Tell me what the file holds and what Streak showed, whichever way it went.

## Not known

- Whether two apps writing different `act_*` files at once is fine on the watch
  (it should be: they are separate files).
- Whether two activity apps can record at the same time. Each writes only when its
  own activity ends, so it should not matter.
- The SDK says the watch has ten open-file slots in all. Streak opens at most
  eight files, one at a time.
- If Streak is not opened for more than about two weeks, older entries fall outside
  its window and are not counted. Its folder scan has the same limit.
- A file in the format is a promise: once apps in the field write `v:1`, a change
  that old readers cannot ignore needs `v:2` and a reader that takes both. An optional
  number added at the end of a row (the load, `a[i][7]`) is one they ignore, so it does not.

## First result on a watch (Jon, 1 November 2026)

HybridX Ride and HybridX Workout, from the CI build, each saved a session on Jon's watch and
Streak counted it: the first time the link has worked on a watch. Not yet reported: which of
Workout's kinds were used, the Streak lines and toasts word for word, the files, the phone sync,
and the other apps (FAMILY_WATCH_TEST.md has the full list).

## Training load (2 November 2026)

Jon's request: bring the family together with a training load, like TrainingPeaks' load and
Performance Manager, shown in Streak. Each app scores its own sessions; Streak builds fitness,
fatigue and form from them (Streak NOTES "Training load").

- **The score** (`Software/Libs/Link/Header/TrainingLoad.hpp`) is Edwards' TRIMP. Each
  minute in the watch's heart-rate zone 1 to 5 counts 1 to 5 points. Zone 0, meaning below
  zone 1 or no heart rate, counts nothing. The zones are the watch's own thresholds
  (`RequestSystemSettings`), by the rule every app already uses: above threshold i is zone
  i + 1, capped at 5. Jon's ride of 1 November (6:41 in zone 1, 1:28 in 2, 4:25 in 3, 3:56 in
  4) scores 39, and a host test pins it.
- **How each app scores:**

  | App | From | Saved screen |
  |---|---|---|
  | Run | `RunStats`' zone seconds, taken at stop, so a treadmill run, saved after its distance, keeps it | "Load 39" in place of the tick |
  | Race | a `LoadMeter`, fed each running second with the trusted heart rate | as Run |
  | Trail | a `LoadMeter`; Trail now keeps the zone thresholds it read | as Run |
  | Workout | its model's zone milliseconds | "Load 39" under the note |
  | Ride | its model's zone milliseconds | as Workout |

- **The file:** the 8th number of each row (see the table above), and why it is not a version
  change.
- **The Streak-line message** carries the load in every app, so the Saved screen shows it
  whether or not Streak is installed.
- **Wrist heart-rate dropouts under-count the load.** The end of Jon's ride of 1 November
  shows one. A strap fixes it; nothing smooths it here.
- **In the simulator** the SDK's heart rate starts at 70 and climbs over the minutes. So an
  80-second test session scores 0 to 4: Workout's stayed under zone 1, and Run's, Race's and
  Trail's each scored 4, which matches by hand (81 s in zone 3 is 3 × 81 / 60 ≈ 4). Non-zero
  loads need the family check's `LONG=1`.
