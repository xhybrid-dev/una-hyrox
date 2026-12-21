# Workspace: HybridX Race for UNA Watch

This workspace holds two folders:
- `una-sdk/`: the UNA Watch SDK (read-only reference; never edit it). `UNA_SDK` points here.
  In Claude Code on the web, `.claude/hooks/session-start.sh` fetches it at
  the commit CI pins (`UNA_SDK_REF` in `.github/workflows/watch-builds.yml`)
  and sets `UNA_SDK`; bump the SDK there and new sessions follow.
- `hybridx-race/`: our app, a HYROX-format race timer for the UNA Watch.

SDK status: pinned at `sdk-v1.8.0` (`15b0306e`) since 20 December 2026 (`sdk-v1.6.2` from
26 October, `sdk-v1.6.0` from 14 October). See `hybridx-race/docs/NOTES.md` 5.21-5.28 and
5.34-5.38 before any SDK or firmware-compatibility work.

## Before any work
1. Read `hybridx-race/docs/HYBRIDX_RACE_BRIEF.md` in full at the start of each phase.
2. Read `hybridx-race/docs/NOTES.md` for decisions and findings so far (create it in Phase 0).
3. Check which phase we are in (Section 13 of the brief) and do only that phase's work.

## Standing rules
- The SDK repo (code and `Docs/`) is the source of truth for the platform. If it conflicts with the brief, follow the SDK, log the conflict in `NOTES.md` and tell Jon.
- Never invent SDK APIs, manifest keys, FIT profile numbers or HYROX pacing data. Ask.
- Use plan mode at the start of each phase. Stop at each gate and summarise: what was done, how it was verified, what Jon must test or decide.
- GUI toolkit is LVGL, starting from `una-sdk/Examples/Apps/RunLVGL`, unless Gate 0 fails.
- Keep race logic in pure C++ with an injected clock, covered by host tests. Build both the watch target and the simulator after every change.
- Embedded rules: no MMU (bounds-check everything), no heap churn in the 1 Hz loop, fixed-size message structs, integer formatting (no `%f`), unsigned deltas for the wrapping ms clock.
- Commit at the end of each phase with a clear message. Tag releases `vX.Y.Z` so the SDK's version script picks them up.
- UI text is British English.
- Names on the watch (2 November 2026, Jon): the app list shows `APP_USER_NAME`, at most 15
  bytes, and the long names spilled over, so they are **X Run, X Trail, X Ride, X Workout and
  X Streak** (with X Sauna and X Weigh-in). **HybridX Race keeps its name** (on the store). Only
  the shown name changed: the folder and file names (`HybridXRun`, ...) stay, and Streak keys
  sessions by the folder, so nobody's data moves. The docs still call the apps by their project
  names (HybridX Run, ...).

## Common commands (confirm against `Docs/sdk-setup.md` in Phase 0)
- Build for the watch: `cmake -G "Unix Makefiles" -S hybridx-race/Software/Apps/HybridXRace-CMake -B hybridx-race/build && cmake --build hybridx-race/build`
- Host tests: see `Docs/unit-testing.md`
- Simulator: see `Docs/Simulator.md` and `Docs/Tutorials/RunLVGL/ARCHITECTURE.md`
- Race's pace plan in the simulator (two races, about 2 minutes): `hybridx-race/docs/experiments/pace_plan_capture.sh [out-dir] [last|target]`

## About Jon
Chartered engineer, runs HybridX (Hyrox coaching platform). Comfortable with TypeScript/Next.js, new to embedded C++. Explain build or toolchain steps he must do himself clearly and one at a time.

## HybridX Streak (`hybridx-streak/`)
A second app in this repo: a weekly-target streak. On a watch it counts the
HybridX apps' sessions (through the activity link, below) and manual logs; it
cannot read other apps' activity folders there. It is independent of HybridX Race.
It also brings the family's **training load** together: fitness, fatigue and form
(`LoadHistory.hpp` and `LoadFormText.hpp`, in `hybridx-link`'s library since S10, the state's optional `"L"`, the Training load screen and
the glance's form line; NOTES "Training load"; the apps' scores: `hybridx-link` "Training load").
And the **family dashboard** (S7, 22 November 2026; NOTES "S7"): **By sport** (this week's time,
sessions and distance from every X app, by kind, and last week's; `Libs/Dash/WeekTotals`, fed by
`LinkReader`) and **Your numbers** (X Training's plan today, X Run's VO2max, X Weigh-in's weight;
`Libs/Dash/FamilyReader`). `Libs/Family` holds **copies** of X Training's and X Weigh-in's readers:
edit the originals, then `hybridx-streak/Utilities/check-family-copies.sh --sync` (CI checks). The
GUI's words are `gui/copy/DashWords`, each measured in pixels (`WheelFontWidths.hpp`, from
`Tools/Fonts/wheel_font_widths.py`).
And the **training load graphs** (S8, 22 November 2026; NOTES "S8"): R1 on Training load opens
fitness and fatigue together (cyan and orange), form, and daily load (`GraphScreen`, `GraphMath.hpp`),
from a daily history (`LoadTrend` in `LoadHistory.hpp`, the state's optional `"H"`) sent on request.
And **form up front** (S9, 23 November 2026; NOTES "S9"): Home's second page, **Form** (`FormHomeScreen`;
L1/L2 from the mountain), the **Opens on** setting (`opensOnLoad`, AppConfig's sixth field), Training load
first in the menu, the form toast after an open's sessions (`EventKind::FormNow`), and the glance's form line
on banked weeks. **S10** (23 November 2026; NOTES "S10"): form on every X app's Saved screen. Streak leaves its
load window in `streak_now.json` (optional `at` and `lw`), and each app projects form with Streak's own model
(`StreakProjector`, `formatStreakForm`; ACTIVITY_LINK.md "Form after a save").
- **Docs:**
  - brief: `hybridx-streak/docs/UNA_STREAK_TRACKER_BRIEF.md`;
  - plan and phases: `PLAN.md`, §11 (S0-S6);
  - findings: `NOTES.md`;
  - look and voice: `DESIGN.md`;
  - the Gate 0 probe: `PROBE.md`.
  Read `PLAN.md` and `NOTES.md` at the start of each Streak phase, and work
  only on that phase.
- **Rules:** the same standing rules as Race apply: plan mode, gates, SDK as
  the source of truth, pure core with host tests, embedded rules, British
  English.
- **Starting points:** the LVGL GUI started from Race's scaffold. The app,
  its glance (`Apps/HybridXStreakGlance-CMake`) and the probe
  (`Tools/Probe`) are separate CMake projects.
- **Releases:** tag them `streak-vX.Y.Z`; `Software/cmake/streak-version.cmake`
  strips the prefix.
- **Watch builds come from CI** (`.github/workflows/watch-builds.yml`, artifact
  `watch-apps`). Local container builds use Ubuntu's compiler plus syscall
  stubs, so they are compile checks only and never go on a watch.
- **Commands:**
  - host tests: `cmake -S hybridx-streak/Tests/Host -B hybridx-streak/build-tests && cmake --build hybridx-streak/build-tests && hybridx-streak/build-tests/hybridx-streak-host-tests`;
  - simulator: `hybridx-streak/Software/Apps/LVGL-GUI/simulator` (see its
    CMakeLists). `build/` is the real app; `build-demo/` (`-DHYBRIDXSTREAK_DEMO=ON`)
    is the S0 design demo.
  - a pretend watch for the real simulator: `docs/experiments/sim_fixtures.sh
    <dir>` (real FIT files from `build-tests/make_fit`), plus
    `build-tests/make_state` for a history. Run the simulator from
    `<dir>/a/b/c/d/e`.
  - a pretend watch as a real one is, with only the HybridX apps' summaries (no
    Activity folders): `docs/experiments/sim_fixtures_link.sh <dir>` (see
    `hybridx-link/docs/ACTIVITY_LINK.md`; `LinkReader` reads them on open);
  - captures:
    - real app: `docs/experiments/capture_real.sh`, `walkthrough_real.sh`;
    - the family dashboard (S7): `docs/experiments/capture_dash.sh` (its pretend watches from
      `sim_fixtures_dash.sh`: every family file written by hand; into `docs/screens/real/s7-*.png`);
    - the training load graphs (S8): `docs/experiments/capture_graph.sh` (a 16-week block from
      `build-tests/make_state <out> 16 0 block`, a first week, an older file; into `s8-*.png`);
    - form up front (S9): `docs/experiments/capture_form.sh` (the form toast, both Home pages, Opens on
      from the phone and from Settings, a first week; into `s9-*.png`);
    - demo: `RECORD=1 capture_screens.sh`, `walkthrough.sh`;
    - glance mock-up: `glance_preview.py build-tests/glance_preview <out.png>`.

## HybridX Activity Link (`hybridx-link/`)
How our activity apps tell Streak what you did on a real watch, where Streak cannot
read other apps' `Activity/` folders (Streak NOTES, Gate 0). Each app leaves its last
16 activities in its own `../SharedData/HybridX/act_<slot>.json`; Streak reads them.
It is not an app. It counts our own apps only, not UNA's built-in ones. Writers so far:
Run (`act_run.json`), Race (`act_race.json`), Trail (`act_trail.json`), Workout
(`act_workout.json`), Ride (`act_ride.json`) and X Training (`act_training.json`, the sixth slot,
its TP4); the reader is Streak. X Sauna stays out (Jon, 27 October 2026). Each writer is
`Service::writeActivityLink` in its own `Service.cpp`, called once the `.fit` has closed.
The other way: Streak leaves `streak_now.json` (`StreakNow`), and each app's
`Service::sendStreakLine()` shows "3 of 4 this week / 8-week streak" on its Saved screen
(ACTIVITY_LINK.md, "The Streak line"), and since S10 where form now stands ("Form now -18, building";
"Form after a save"). The library also holds Streak's load model (`LoadHistory.hpp`, `LoadFormText.hpp`).
And X Energy's `energy_now.json` (`EnergyNow.hpp`, X Energy SL3): each activity app's `Service::readEnergy()`
puts `energy_start`, `energy_end` and `readiness` in its session (developer fields 20 to 22; ACTIVITY_LINK.md
"Energy in the FIT files"), and Streak's Your numbers shows Energy and readiness.
- **Docs:** the format, the rules and how to add an app: `hybridx-link/docs/ACTIVITY_LINK.md`.
  Read it at the start of each link phase (phases 1-4 in its table).
- **Rules:** the same standing rules as Race apply. One writer per file; the reader opens
  the fixed names in `kSlotPaths` and never lists the folder.
- **Layout:** the original is `Software/Libs/Link` (pure, no file I/O). Each app keeps a
  byte-identical copy in its own `Software/Libs/Link`; `Utilities/check-link-copies.sh`
  checks it (`--sync` copies the original over), and CI runs it. Change the original,
  never a copy.
- **Commands:**
  - host tests: `cmake -S hybridx-link/Tests/Host -B hybridx-link/build-tests && cmake --build hybridx-link/build-tests && hybridx-link/build-tests/hybridx-link-host-tests`;
  - the family check (X Training, Run, Race, Trail, Workout and Ride save into one shared folder,
    Workout three times, as Free, Strength and Circuit, then Streak opens twice and must count each
    of the eight once, as its own kind, and each summary's training load must match its `.fit`'s
    records and Streak's fitness, fatigue and form a reference; each app's form after its save must
    match a reference of Streak's model; each `.fit` must carry a pretend X Energy's Energy and
    readiness; X Run must read X Training's
    minutes for its VO2max once): `hybridx-link/docs/experiments/family_check.sh [out-dir]`
    (about 20 minutes; `LONG=1` for 11-minute sessions and Streak's default minimum;
    `TREADMILL=1` for a treadmill Run; needs the seven simulators built);
  - the family on a watch, Jon's step-by-step test: `hybridx-link/docs/FAMILY_WATCH_TEST.md`.
- **The store release** (phase P, 3 November 2026): the eight listings (X Streak and its
  glance, X Run and the VO2max glance, X Trail, X Workout, X Ride, and HybridX Race 1.1.0), the
  release day and each listing's store text: `hybridx-link/docs/STORE_RELEASE.md`.
  - Each app has its own packager, `Utilities/pack-store-zip.sh [--glance] [--expect-version X.Y.Z]`,
    copied from X Weigh-in's. It checks the portal's rules and that the APP_ID agrees everywhere.
  - Each app has `docs/experiments/store_previews.sh`, which keeps its walkthrough's screens as
    `Resources/previews/`. A glance's previews come from `glance_preview.py --store`.
  - CI artifacts: `streak-store-zip`, `run-store-zip`, `trail-store-zip`, `workout-store-zip`
    and `ride-store-zip`. Each is a dry run until its tag (`streak-v1.0.0`, ...).
  - The portal's App IDs (9 November 2026): X Streak `BF63291BD26E20AC`, X Streak Glance
    `BC8BFA0808314DB6`, X Run `D0A3ADE4AF694DB2`, VO2max Glance `A38E5C0975D2394A`, X Trail
    `1C83FDDE4EA3C880`, X Workout `B9171EBAF7066A30`, X Ride `58F141AE44428F51` (Race keeps
    `5C4D6F49335E5E17`). Each is in its CMake file, manifest and simulator. The packagers still
    name the development IDs, only to refuse them.
  - **The brand** (phase B, 9 November 2026): the family's icons and store images in the HybridX
    brand, one colourway per app (Race Classic, Run Engine, Trail Moss, Ride Velodrome, Workout
    Iron, Streak Glacier).
    - The tools are in `hybridx-link/Tools/Brand/` (`README.md`).
    - `make_icons.py` writes every app's `Resources/icon_*.png`, the glances' store icons and the
      1024 px masters.
    - `store_images.py` writes each listing's `docs/store/`: a 1920 × 1080 banner first, then
      1080 × 1080 cards. It fails on any text under 4.5:1, measured against the real pixels
      under it.
    - The apps' own `Resources/make_icons.py` are gone.

## HybridX Trail (`hybridx-trail/`)
A third app: breadcrumb route navigation for runners and trail runners. You
load a GPX, follow the line, and get a buzz when you go off course. It is
independent of Race and Streak.
- **Docs:**
  - brief, plan and phases (§6, T0-T5): `hybridx-trail/docs/HYBRIDX_TRAIL_BRIEF.md`;
  - findings: `NOTES.md`;
  - the Gate T0 probe: `PROBE.md`;
  - the draft request to UNA about phone delivery: `UNA_GPX_REQUEST.md`.
  Read the brief and `NOTES.md` at the start of each Trail phase, and work
  only on that phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** the pure route core (GPX reader, thinning, route maths) is
  `Software/Libs/Core`, shared by the probe (`Tools/Probe`) and the future app.
  Routes go in the app's `Routes/` folder: over USB for development, and from
  the phone over the watch's BLE File Transfer Service for release (NOTES,
  "Phone delivery over BLE"). The Android sender is `Tools/RouteSender`
  (plain Java, no Gradle; its README has the test plan).
- **Activity link:** on each saved run, `Service::writeActivityLink` adds the run to
  `../SharedData/HybridX/act_trail.json` for Streak (Trail NOTES "Activity link").
  `Software/Libs/Link` is a **copy** of `hybridx-link`'s code (edit the original, then
  `hybridx-link/Utilities/check-link-copies.sh --sync`). `docs/experiments/sim_run.sh`
  takes `DISCARD=1`.
- **Run link:** Trail leaves its runs' steady minutes in the shared folder for
  HybridX Run's VO2max (NOTES "Run link"; plan in `hybridx-run/docs/VO2_LINK_PLAN.md`).
  `Software/Libs/Vo2Link` holds **copies of Run's window code** (edit Run's, then
  `Utilities/check-vo2-link-copies.sh --sync`; CI checks they match).
- **Watch builds come from CI**, as for Streak. So does the Route Sender APK
  (`.github/workflows/route-sender.yml`, artifact `route-sender-apk`).
- **Commands:**
  - host tests: `cmake -S hybridx-trail/Tests/Host -B hybridx-trail/build-tests && cmake --build hybridx-trail/build-tests && hybridx-trail/build-tests/hybridx-trail-host-tests`;
  - probe simulator: `hybridx-trail/Tools/Probe/Software/Apps/Probe-GUI/simulator`.
    Put GPX files in `Tools/Probe/Software/Output/Routes/` and run it from
    `build/bin`;
  - test routes: `python3 hybridx-trail/Tools/TestRoutes/make_test_gpx.py <folder>`.
  - app simulator: `hybridx-trail/Software/Apps/LVGL-GUI/simulator` (routes
    in `Software/Output/Routes/`, from `Tools/TestRoutes/make_sim_routes.py`;
    `sim-reverse.gpx` is run backwards by the simulated runner: the wrong way);
  - captures: `hybridx-trail/docs/experiments/capture_screens.sh [out-dir]`
    (every screen, into `docs/screens/`); `capture_t4.sh [out-dir]` (the wrong
    way, and the run after the finish with its FIT checked; into `t4-*.png`);
    `sim_run.sh` for a quick run.
  - the field-test amendments (T4, 24 November 2026; NOTES "T4"): off course at
    20 m (back within 12 m), the wrong-way alert (`Core/WrongWay`, and the
    tracker's turnaround rule), the banner as a cap across the top, the run's
    time and distance after the finish, and the app's folder on the route list
    (a store install's is the App ID, `Apps/1C83FDDE4EA3C880`).
  - the store update 1.1.0 and the November competition entry: `hybridx-trail/docs/SUBMISSION.md`
    (tag `trail-v1.1.0`, CI artifact `trail-store-zip`; previews `docs/experiments/store_previews.sh`,
    gallery `hybridx-link/Tools/Brand/store_images.py trail`).
  - Route Sender (Android APK, with host tests):
    `hybridx-trail/Tools/RouteSender/build.sh`. It uses `$ANDROID_HOME` if
    set, else Ubuntu's `android-sdk-platform-23 aapt apksigner zipalign
    dalvik-exchange` (dl.google.com is blocked in the container).

## HybridX Intervals (`hybridx-intervals/`) — RETIRED (14 October 2026)
No further work: UNA is building structured workouts into Running (see
`hybridx-race/docs/NOTES.md` 5.25). Code and notes stay for reference only.
A fourth app: structured workouts (warm-up, work and rest steps with pace or
heart-rate targets, repeats, cool-down) for running. It is independent of Race,
Streak and Trail.
- **Docs:** findings, decisions and phases: `hybridx-intervals/docs/NOTES.md`
  (P0-P3, gates); the workout file format: `WORKOUT_FILE.md`; the retired
  P0 probe: `PROBE.md`. Read `NOTES.md` at the start of each Intervals phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** the pure core (model, parser, engine, runner, store, text) is
  `Software/Libs/Core`; the service (from RunLVGL) `Software/Libs/App`; the GUI
  `Software/Apps/LVGL-GUI`. A workout is always a JSON file in the app's
  `Workouts/` folder: over USB now, from the phone over BLE FTS later (Trail's
  Route Sender shows how).
- **Watch builds come from CI**, as for Streak and Trail.
- **Commands:**
  - host tests: `cmake -S hybridx-intervals/Tests/Host -B hybridx-intervals/build-tests && cmake --build hybridx-intervals/build-tests && hybridx-intervals/build-tests/hybridx-intervals-host-tests`;
  - simulator: `hybridx-intervals/Software/Apps/LVGL-GUI/simulator`;
  - example workouts: `hybridx-intervals/Tools/TestWorkouts/`;
  - a run in the simulator: `docs/experiments/sim_run.sh [workout] [seconds]`;
    every screen: `docs/experiments/capture_screens.sh [out-dir]` (into
    `docs/screens/`).

## HybridX Run (`hybridx-run/`)
A fifth app, and a test: the SDK's RunLVGL copied, plus a VO2max estimate
worked out live during the run (ACSM running equation, %HRR ≈ %VO2R, max HR
entered or Tanaka from birth year and month), with a VO2max glance. It
exists to check the method against a Garmin. It is independent of the other
apps.
- **Docs:** findings, decisions, method, phases (R0-R6) and the review:
  `hybridx-run/docs/NOTES.md`. Read it at the start of each Run phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** the pure VO2max core `Software/Libs/Core` (its only SDK use is
  the JSON reader and writer); the service (from RunLVGL) `Software/Libs/App`;
  the GUI `Software/Apps/LVGL-GUI`.
- **Watch builds come from CI**, as for the others. Tags `run-vX.Y.Z`.
- **Commands:**
  - host tests: `cmake -S hybridx-run/Tests/Host -B hybridx-run/build-tests && cmake --build hybridx-run/build-tests && hybridx-run/build-tests/hybridx-run-host-tests`;
  - simulator: `hybridx-run/Software/Apps/LVGL-GUI/simulator`;
  - a run in the simulator: `docs/experiments/sim_run.sh [seconds] [shots]
    [app_config.json]` (`SEED=1` for a history; `DISCARD=1` discards; `TREADMILL=1` a treadmill
    run, with `TREAD_TENTHS`/`TREAD_FINE` for the entry, `TREAD_SKIP=1` or `TREAD_CLOSE=1`); the VO2max screens:
    `docs/experiments/capture_vo2.sh [out-dir]` (into `docs/screens/`);
  - Trail's and X Training's runs counted by Run (synthetic files): `docs/experiments/sim_trail_ingest.sh`
    (needs the simulator and `build-tests/make_trail_run`; NOTES "X Training's runs");
  - cadence and step length (live Form face, summary Form face, FIT lap and session averages):
    `docs/experiments/fit_form_report.py <file.fit>` checks a saved file's averages against its own
    records (the simulator has a cadence mock, so `sim_run.sh` shows 170 spm);
  - the run detail faces (zones, best splits, pacing and drift): `docs/experiments/fit_detail_report.py
    <file.fit> --log <simulator log>` recomputes them from a saved file and compares (it scales the
    integrated distance to the session total; the simulator's mock speed and distance disagree);
  - **Resume later** (29 November 2026, on branch `claude/gracious-volta-gm8lkr`, not merged; NOTES "Resume later"):
    a paused plain run can be kept for next time (a journal of what fed it, `Core/RunJournal.hpp` and
    `App/JournalFile`, replayed on opening; the `.fit` is made at Save & End). `docs/experiments/sim_resume.sh
    [before] [after] [shots]` runs it in the simulator (`TWICE=1`, `DISCARD=1`, `TREADMILL=1`) and
    `fit_prefix_compare.py` checks the replay against the live file byte for byte. Unproven on a watch: NOTES lists what to test;
  - a run's FIT: `docs/experiments/fit_vo2_report.py <file.fit>`; a tuning
    log: `docs/experiments/vo2_log_report.py [--max-hr N] <vo2_*.csv>` (also shows
    what the raw GPS speed would have given, from the `scale` column).
- **Treadmill mode** (NOTES "Treadmill"): a main-menu switch; the SDK's cadence-to-stride model
  (`CadenceStrideModel`, `TreadmillSpeedEstimator`) gives speed and distance, the console's distance
  is asked for after Save (`TreadmillDistanceScreen`), no VO2max. A treadmill `.fit`:
  `docs/experiments/fit_treadmill_report.py <file.fit> [--entered M] [--link act_run.json]`.
- **Activity link:** on each saved run, `Service::writeActivityLink` adds the run to
  `../SharedData/HybridX/act_run.json` for Streak (`hybridx-link/docs/ACTIVITY_LINK.md`;
  Run NOTES "Activity link"). `Software/Libs/Link` is a **copy** of `hybridx-link`'s code:
  edit the original, then `hybridx-link/Utilities/check-link-copies.sh --sync`.
- **The VO2max glance** (R6): `Software/Apps/HybridXRunGlance-CMake` with
  `Software/Libs/Glance`; it reads the app's `../SharedData/HybridX/vo2max.json`.
  Preview (the simulator cannot run glances):
  `docs/experiments/glance_preview.py build-tests/glance_preview <out.png>`.

## X Weigh-in (`x-weighin/`)
A sixth app: an on-watch weight tracker in kg. Weigh in on the watch, see the
smoothed trend (a tracker: no goals or warnings for now). Height (and the starting weight) come from
the UNA profile; birth date and sex are phone config fields. The data stays on
the watch: no phone app, and no activity FIT files, so nothing syncs to UNA or
Strava. It is independent of the other apps.
- **Docs:** findings, decisions and phases (W0-W4): `x-weighin/docs/NOTES.md`.
  Read it at the start of each Weigh-in phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** started from the SDK's Waypoint tutorial (LVGL). The pure core
  `Software/Libs/Core`; the service `Software/Libs/App`; the GUI
  `Software/Apps/LVGL-GUI`. The glance is a second `.uapp`
  (`Apps/XWeighInGlance-CMake`, `Software/Libs/Glance`, as Streak's): it reads
  the log's SharedData copy and never writes.
- **Watch builds come from CI**, as for the others. Tags `weighin-vX.Y.Z`.
- **Commands:**
  - host tests: `cmake -S x-weighin/Tests/Host -B x-weighin/build-tests && cmake --build x-weighin/build-tests && x-weighin/build-tests/x-weighin-host-tests`;
  - simulator: `x-weighin/Software/Apps/LVGL-GUI/simulator` (settings in
    `Software/Output/app_config.json`);
  - a run in the simulator, with screenshots: `docs/experiments/sim_run.sh [shots-dir] [app_config.json]`;
  - every screen in the simulator, and a weigh-in round trip:
    `docs/experiments/capture_screens.sh [out-dir]` (into `docs/screens/`);
  - a sample log: `build-tests/make_log <out.csv> [days] [seed]`; a log's trend
    day by day: `build-tests/trend_csv <weighins.csv>`; its chart:
    `docs/experiments/trend_chart.py <trend.csv> <out.png>`;
  - the glance (the simulator cannot run glances): a mock-up from the real
    layout code, `docs/experiments/glance_preview.py build-tests/glance_preview
    <out.png>`;
  - the store packages (two listings: the app, and the glance, which needs
    it): `Utilities/pack-store-zip.sh` and `--glance` (CI artifact
    `weighin-store-zip`); the glance's previews: `glance_preview.py
    build-tests/glance_preview <out.png> --store Resources/Glance/previews`;
    the steps: `docs/SUBMISSION.md`;
  - store images (previews, mock-ups, marketing, one set per listing):
    `docs/experiments/store_images.py build-tests/glance_preview docs/store`.

## X Velocity (`x-velocity/`)
A seventh app, at the brief stage: a gym tool. It counts reps, measures bar speed
per rep (velocity-based training, with a buzz when the set slows past a cut-off),
and runs a jump test (height from flight time). It is independent of the other apps;
its rep counter is meant to be reused by Race for wall balls and burpees later.
- **Docs:** brief, plan and phases (V0-V5): `x-velocity/docs/X_VELOCITY_BRIEF.md`;
  the desk study and findings: `NOTES.md`; the Gate V0 probe plan and Jon's
  gym-session protocol: `PROBE.md`. Read the brief and `NOTES.md` at the start of
  each Velocity phase, and work only on that phase.
- **Rules:** the same standing rules as Race apply. Recorded probe sets are the
  host-test data: never tune the counter on a set without adding it as a test.
- **Watch builds come from CI**, as for the others. Tags `velocity-vX.Y.Z`
  (the name is still Jon's decision, brief §11).

## Trail Quest (`trailquest/`)
A ninth app, and a game: a Game Boy-style, turn-based trail-running adventure.
You run "The Ridge" (5 stages), choose routes at forks, meet original creatures
("Trail Spirits") that become running partners, and win short duels with pace and
grit; each stage ends with a boss. Planned extra: Daily Trail (a run seeded from
the date). It is independent of the other apps. Original only: no Pokémon names,
creatures, moves, art or type chart (brief section 9).
- **Docs:** brief, plan and phases (Q0-Q6): `trailquest/docs/TRAILQUEST_BRIEF.md`;
  findings, decisions and the gate records: `NOTES.md`; look and voice:
  `DESIGN.md`. Read the brief and `NOTES.md` at the start of each phase, and work
  only on that phase. Where the brief and `NOTES.md` disagree, `NOTES.md` is right.
- **Rules:** the same standing rules as Race apply. Also:
  - the GUI runs at **10 frames a second** and gets one button code per frame, so
    the game is turn-based and any timing input needs zones of at least two frames;
  - the buzzer's **pitch** (SDK v1.6.0) plays only on new enough firmware, so every
    sound must work as rhythm alone; the vibro carries the meaning;
  - the display is round: keep text inside the circle;
  - colours are on the display's grid (each channel 0x00, 0x40, 0x80 or 0xC0);
  - the GUI process links none of the library sources, so **anything the GUI uses
    from `Libs/Core` must be header-only**; the simulator hides this, the watch
    build catches it.
- **Layout:** the pure core `Software/Libs/Core`: the timing beat, the feedback
  table, and (Q1) the game itself: data tables in `Header/data/` (moves,
  spirits, items, stages; header-only), the duel, encounters, the run flow
  (`Run`), the save, and the Daily Trail seed. Every chance comes from one
  seeded `Rng`, so a seed and the inputs replay a game exactly. `Session` (Q2)
  is the game as the service runs it; `View.hpp`, `Layout.hpp`, `TextFit.hpp`
  and `Narrate.hpp` are what the GUI draws from, and every string is
  host-tested to fit the round face clear of the bezel arcs. The service
  `Software/Libs/App` runs the Session and answers each command with
  snapshots; the GUI `Software/Apps/LVGL-GUI` (eight screens, a screen manager
  with no heap, the sprite expander) draws them. The story pages (Q3) are
  `Header/data/Story.hpp`, shown by `StoryScreen`. No glance. Art is drawn by
  `Tools/Art/gen_art.py` into `assets/sprites/sprites.c`; never edit that file.
- **Watch builds come from CI**, as for the others. Tags `trailquest-vX.Y.Z`.
  Local watch builds are compile checks only (the stub recipe is in `NOTES.md`).
- **Commands:**
  - host tests: `cmake -S trailquest/Tests/Host -B trailquest/build-tests && cmake --build trailquest/build-tests && trailquest/build-tests/trailquest-host-tests`;
  - balance (built with the tests; `docs/BALANCE.md` has the targets and how to
    read them): every spirit, many duels, `build-tests/balance_sim [n] [--md out]
    [--csv out]`; whole games, `build-tests/run_sim [runs] [casual|good|menu]
    [--md out]`. Re-run both after changing any number in `Libs/Core`;
  - simulator: `trailquest/Software/Apps/LVGL-GUI/simulator` (a Ninja build in
    its `build/`; run `build/bin/TrailQuestSimulator`; keys 1-4 are L1-R2);
  - screens, cut to the round face: `docs/experiments/capture_screens.sh [out-dir]`
    (a scripted stage 1 with its story pages and stage 2's start, every screen,
    into `docs/screens/q3-*.png`);
    `docs/experiments/tune_balance.py` retunes the stage softening and boss stamina; `docs/experiments/sim_play.sh [seed]` plays stages 1-3 to the clear (beat off)
    and checks the save is picked up again; `capture_boss.sh [stage] [out-dir]`
    starts just before a stage's boss and captures its warning and twist. All
    replace the save in `Software/Output`; `TRAILQUEST_SEED` fixes the simulator's seed;
  - art: `python3 trailquest/Tools/Art/gen_art.py` (writes the sprites and a
    preview sheet); icons: `python3 trailquest/Resources/make_icons.py`;
  - release (Q5): the store package `trailquest/Utilities/pack-store-zip.sh` (CI artifact
    `trailquest-store-zip`; a dry run until a `trailquest-v*` tag; the tag, the portal
    app and the upload are Jon's), previews `docs/experiments/store_previews.sh`, other
    captures `capture_skill.sh`, `capture_beats.sh`, `capture_finale.sh`; the steps and the
    store text: `docs/SUBMISSION.md`; `CHANGELOG.md`.

## Knitting (`knitting/`)
An eighth app: a knitting counter. Press a button for every row, group rows into
sets (rows and sets, like reps and sets), and see the rows in this set (big), the
set number and the total rows (small). Buttons: R1 counts a row (hold: undo a row),
L1 starts the next set, L2 resets (hold 0.8 s: the kernel opens the music controls on an L2 hold, so it must
be short; the music control is also asked to be off while the app runs), R2 exits. It is an activity-free utility: no GPS, no FIT files,
nothing syncs. It is independent of the other apps.
- **Docs:** findings, decisions and phases (K0-K5): `knitting/docs/NOTES.md`.
  Read it at the start of each Knitting phase, and work only on that phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** as X Weigh-in: the pure core `Software/Libs/Core` (header-only where
  the GUI uses it), the service and messages `Software/Libs/App`, the GUI
  `Software/Apps/LVGL-GUI`, the watch build `Software/Apps/Knitting-CMake`.
- **Watch builds come from CI**, as for the others. Tags `knitting-vX.Y.Z`. App ID
  `CDA5282FFDCE502F` (portal-issued). The store package (`Utilities/pack-store-zip.sh`,
  CI artifact `knitting-store-zip`) and the release steps: `docs/SUBMISSION.md`.
- **Commands:**
  - host tests: `cmake -S knitting/Tests/Host -B knitting/build-tests && cmake --build knitting/build-tests && knitting/build-tests/knitting-host-tests`;
  - simulator: `knitting/Software/Apps/LVGL-GUI/simulator` (keys 1-4 are L1, L2, R1, R2);
  - a run in the simulator, with screenshots: `docs/experiments/capture_screens.sh [out-dir]`
    (into `docs/screens/`). It needs Xvfb, xdotool and ImageMagick. Also
    `resume_check.sh` (the saved count) and `hold_check.sh` (the holds; key
    down, wait, key up, as on the watch); `store_previews.sh` (the four store
    previews, into `Resources/previews/`); store images (watch mock-ups in teal
    and white, cards, banner): `UNA_SDK=... python3 docs/experiments/store_images.py docs/store`.
  - a local watch compile check needs Race's `syscall_stubs.c` built with
    `-mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard -mthumb`, and `pyelftools`.

## X Sauna (`x-sauna/`)
A tenth app: a sauna and cold-plunge tracker. Start a session as Sauna → Cold plunge
or Just sauna (which alternates Sauna and Rest), press a lap button to swap phase, and
record time, heart rate and the watch's temperature (plus HR recovery and an optional
Rest phase). It is an activity with a FIT file (SA2 onwards). It is independent of the
other apps. The SA0 probe build lives on branch `claude/x-sauna-sa0`; the SA2 service
and file on `claude/x-sauna-sa2`; the SA3 screens on `claude/x-sauna-sa3`.
- **Docs:** findings, decisions and phases (SA0-SA4): `x-sauna/docs/NOTES.md`.
  Read it at the start of each Sauna phase, and work only on that phase. The draft
  request to UNA (the activity's title, and the cards it shows): `UNA_SAUNA_REQUEST.md`.
- **Rules:** the same standing rules as Race apply. Also: the watch's temperature
  sensor (`AMBIENT_TEMPERATURE`) has never been read on a watch, so its unit,
  whether it is air or skin, and how it behaves in heat are unknown until Gate SA0.
  Never advise wearing the watch in a sauna or in water until Jon has confirmed
  UNA's published limits allow it.
- **Layout:** as Knitting: the pure core `Software/Libs/Core` (header-only where the
  GUI uses it), the service and messages `Software/Libs/App`, the GUI
  `Software/Apps/LVGL-GUI` (screens ported from Race's: R2 laps, R1 opens the action
  menu, L1/L2 turn the faces; a screen builds only what is on show, because the LVGL
  pool is 36 KB; NOTES "The LVGL pool"), the watch build `Software/Apps/Sauna-CMake`. The FIT writer
  (`Software/Libs/App/.../ActivityWriter`) is a trimmed copy of Race's; the temperature
  goes in a developer field, never the standard one (it is not the air temperature).
  The UNA app makes a card of every developer field and titles the activity from the
  sport only ("Training"), so the session carries `sauna_minutes`, `plunge_seconds` and
  `rounds` for those cards (NOTES, "Gate SA3: the first real sauna").
- **Watch builds come from CI**, as for the others. Tags `sauna-vX.Y.Z`. Development
  APP_ID `400AE282F6C2C161` (md5 of `XSauna`); the portal issues the real one at SA4.
- **Commands:**
  - host tests: `cmake -S x-sauna/Tests/Host -B x-sauna/build-tests && cmake --build x-sauna/build-tests && x-sauna/build-tests/x-sauna-host-tests`;
  - simulator: `x-sauna/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its
    `build/`; run `build/bin/XSaunaSimulator`; keys 1-4 are L1, L2, R1, R2). It has no
    temperature sensor, so the service makes a reading up and the screen says so;
  - every screen in the simulator, by key presses (a whole session, then a
    discarded one), with screenshots, then the file it writes decoded:
    `docs/experiments/capture_screens.sh [out-dir]` (about 100 seconds, into
    `docs/screens/sa3-*.png`; needs Xvfb, xdotool, ImageMagick and `pip install
    fitdecode`);
  - the text-fit audit (worst-case text on every screen, measured with LVGL, clear
    of the bezel arcs): `docs/experiments/audit.sh` (about 10 seconds; run it after
    any change to a screen's text or layout);
  - the FIT file from the real writer in four scenarios, decoded by fitdecode:
    `docs/experiments/fit_check.sh [work-dir]`;
  - a local watch compile check: the recipe in Trail Quest's NOTES ("Toolchain notes"),
    using `x-sauna/Software/Apps/Sauna-CMake`; icons: `python3 x-sauna/Resources/make_icons.py`.

## HybridX Ride (`hybridx-ride/`)
An eleventh app: rides that count in HybridX Streak. SDK v1.6.2 connects heart-rate
straps only (`Kind::HRM`; the cadence and power bits are reserved and ignored, and no
sensor type carries bike data: the Gate B0 probe confirmed it on Jon's watch), so the
app is **heart rate plus GPS outdoors, and time plus heart rate indoors**, to be extended
when UNA adds sensors. A main-menu switch chooses Outdoor or Indoor. Outdoors: **auto-pause**
(the SDK Cycling example's detector, `Core/Header/AutoPause.hpp`; On/Off on the main menu) and
time or **distance auto laps** (1 to 25 km). Indoors: **Free, Intervals or Tabata** on the turbo
(`RidePlan.hpp`, `PlanRunner.hpp`, `RidePlanText.hpp`, cut from Workout's; Ride NOTES section 6).
It saves a cycling
FIT file (outdoor sub_sport Generic, indoor IndoorCycling), writes the activity link
(`act_ride.json`, `Sport::Ride`) and shows the Streak line. It is independent of the other
apps. The Gate B0 probe stays in `Tools/Probe`.
- **Docs:** findings, decisions, phases (B0 probe, R1 the app) and Jon's test steps:
  `hybridx-ride/docs/NOTES.md`; the probe's steps `PROBE.md`; the draft request to
  UNA `UNA_BIKE_SENSORS_REQUEST.md`. Read `NOTES.md` at the start of each Ride phase.
- **Rules:** the same standing rules as Race apply. Never name the reserved bits as
  SDK kinds: they are sent as raw numbers until the SDK defines them. No FIT numbers
  beyond the SDK's `FitProfile.hpp` (road and mountain sub-sports need verified ones).
  Distance and climb are integer centimetres, speed integer mm/s, in the model.
- **Layout:** from HybridX Workout's, plus the Cycling example's GPS: the pure core
  `Software/Libs/Core` (header-only where the GUI uses it; `RideSettings` is the
  service's), the service and messages `Software/Libs/App`, the GUI
  `Software/Apps/LVGL-GUI` (screens build only what is on show), the watch build
  `Software/Apps/HybridXRide-CMake` (app folder `HybridXRide`, which Streak keys sessions
  by). `Software/Libs/Link` is a **copy** of `hybridx-link`'s code (edit the original,
  then `hybridx-link/Utilities/check-link-copies.sh --sync`). The probe is
  `Tools/Probe` (app folder `RideProbe`, APP_ID `10808682C0E2ED6A`; it writes
  `Logs/probe_<utc>.csv`).
- **Activity link:** on each saved ride, `Service::writeActivityLink` adds it to
  `../SharedData/HybridX/act_ride.json` (distance outdoors, 0 indoors), then `sendStreakLine()`.
- **Watch builds come from CI**, as for the others (`HybridXRide_<version>.uapp` and
  `RideProbe_0.1.0.uapp` in `watch-apps`). Tags `ride-vX.Y.Z`. App ID
  `58F141AE44428F51` (portal-issued, 9 November 2026; the development one was `250009C2B1049597`).
- **Commands:**
  - host tests: `cmake -S hybridx-ride/Tests/Host -B hybridx-ride/build-tests && cmake --build hybridx-ride/build-tests && hybridx-ride/build-tests/hybridx-ride-host-tests`
    (the probe's three tests are in the same binary);
  - simulator: `hybridx-ride/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its
    `build/`; run `build/bin/HybridXRideSimulator`; keys 1-4 are L1, L2, R1, R2). It has a
    GPS (a fix after about 4 s, then 20 to 30 km/h round a loop) and a constant barometer;
  - every screen by key presses (an outdoor ride with an auto lap, a pause and an auto-pause, a
    discarded one, an indoor Intervals session), then both files, the sidecars, `act_ride.json`
    and the Streak line checked: `docs/experiments/capture_screens.sh [out-dir]` (about 4
    minutes, into `docs/screens/r1-*.png`; needs Xvfb, xdotool, ImageMagick, fitdecode). The
    simulator's GPS never stops: a file `Software/Output/sim_stopped` reads its speed as 0
    (simulator-only code), for an auto-pause;
  - the text-fit audit: `docs/experiments/audit.sh` (about 10 seconds; after any change to a
    screen's text or layout; the wheel menu is the SDK's widget and is not audited);
  - the FIT file from the real writer in nine scenarios (full, outdoor, autolap, nohr, crash,
    autopause, distlap, intervals, tabata), decoded: `docs/experiments/fit_check.sh [work-dir]`;
  - a local watch compile check: the recipe in Trail Quest's NOTES ("Toolchain notes"), using
    `hybridx-ride/Software/Apps/HybridXRide-CMake` (needs `gcc-arm-none-eabi`, `pyelftools`, `Pillow`);
    icons: `python3 hybridx-link/Tools/Brand/make_icons.py` (all the family's);
  - probe simulator: `hybridx-ride/Tools/Probe/Software/Apps/LVGL-GUI/simulator`. Its mock
    kernel never answers accessory requests, so only a watch shows the states.

## HybridX Workout (`hybridx-workout/`)
A twelfth app: gym and HIIT sessions that count in HybridX Streak. It builds on the SDK's
Workout example (`una-sdk/Examples/Apps/Workout`: laps, heart-rate zones, calories, the
time-alert auto lap) and adds the activity link and the Streak line. Built: strength sets,
HIIT timers (EMOM, AMRAP, Tabata, custom) and Hyrox-style circuits in the core (W1:
`SessionPlan`, `PlanRunner`, which the service runs), the FIT sport per kind and `set`
messages (W2), and their screens (W3: Type and Settings on the main menu, a live face per kind,
the done menu, the summary; their words in `PlanText.hpp`). Later: training load (W4). It is
independent of the other apps.
- **Docs:** findings, decisions and phases (W0-W4): `hybridx-workout/docs/NOTES.md`. Read it
  at the start of each Workout phase, and work only on that phase.
- **Rules:** the same standing rules as Race apply.
- **Layout:** from X Sauna's (its newer layout and watch-proven FIT writer), with Race's strap
  request, activity link and Streak line: the pure core `Software/Libs/Core` (header-only where
  the GUI uses it; `WorkoutSettings` is the service's), the service and messages
  `Software/Libs/App`, the GUI `Software/Apps/LVGL-GUI` (screens build only what is on show),
  the watch build `Software/Apps/HybridXWorkout-CMake`. `Software/Libs/Link` is a **copy** of
  `hybridx-link`'s code (edit the original, then `hybridx-link/Utilities/check-link-copies.sh --sync`).
- **Activity link:** on each saved workout, `Service::writeActivityLink` adds it to
  `../SharedData/HybridX/act_workout.json` (Strength for strength, Hybrid for a circuit, Workout
  for the rest), then `sendStreakLine()`.
- **Watch builds come from CI**, as for the others. Tags `workout-vX.Y.Z`. App ID
  `B9171EBAF7066A30` (portal-issued, 9 November 2026; the development one was `A294992CFC56DBE9`).
- **Commands:**
  - host tests: `cmake -S hybridx-workout/Tests/Host -B hybridx-workout/build-tests && cmake --build hybridx-workout/build-tests && hybridx-workout/build-tests/hybridx-workout-host-tests`;
  - simulator: `hybridx-workout/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its
    `build/`; run `build/bin/HybridXWorkoutSimulator`; keys 1-4 are L1, L2, R1, R2);
  - every screen by key presses, with a pretend Streak summary, then the file, the sidecar,
    `act_workout.json` and the Streak line checked: `docs/experiments/capture_screens.sh [out-dir]`
    (a Free workout; about 2.5 minutes, into `docs/screens/w0-*.png`; needs Xvfb, xdotool,
    ImageMagick, fitdecode);
  - the kinds' screens by key presses (the kind and settings chosen on screen, a whole strength
    workout and circuit, a look at EMOM, AMRAP and Tabata), then both files and
    `act_workout.json` checked: `docs/experiments/capture_plans.sh [out-dir]` (about 4 minutes,
    into `docs/screens/w3-*.png`);
  - the text-fit audit: `docs/experiments/audit.sh` (about 10 seconds; after any change to a
    screen's text or layout);
  - the FIT file from the real writer in ten scenarios (full, autolap, nohr, crash, and one per
    kind of workout: strength, emom, amrap, tabata, custom, circuit), decoded, with the calories
    worked out again from the records and each kind's sport, laps and sets checked:
    `docs/experiments/fit_check.sh [work-dir]`;
  - one workout of each kind through the real service in the simulator (the plan written into
    `settings.json`; about 9 minutes): `docs/experiments/sim_plan.sh [type ...]`;
  - a local watch compile check: the recipe in Trail Quest's NOTES ("Toolchain notes"), using
    `hybridx-workout/Software/Apps/HybridXWorkout-CMake`.

## HybridX Training (`hybridx-training/`)
A thirteenth app, **X Training** on the watch (Jon, 14 November 2026; first briefed as
"HybridX Plan"): training plans on the watch. Everything X Run records, plus three built-in
plans (10K, half marathon, VO2max block) at three levels on the runner's own days. The runner
enters a recent 5K (and optionally a half) on the phone; the watch works out the paces
(Daniels–Gilbert equations), the calendar and each day's workout, dosed by time, and runs it
through the SDK's own workout engine, gauges and alerts. Plus a glance with today's workout (TP6).
Joins the family (a new `act_training.json` slot for Streak; X Run's VO2max both ways).
TP0 (decisions, the independent review, desk checks), TP1 (the pure core, host-tested) and TP2
(the app: X Run copied, X Run's VO2max parts removed, today's session run through the workout
engine and logged in `plan.json`) are done; TP3, the screens (Today, This week, Plan, Paces, New plan,
Settings, the rep result, the held R2, the Saved lines), is built and at its gate (NOTES "TP3"). TP5, the plan's memory (missed sessions, offers,
moves, pauses, recalibration; `PlanRules`, `plan_sim`), is built, and Jon agreed its plan and rules on 17 November 2026 (NOTES "TP5"); it ships in 1.1.0. TP4, the family,
is built and at its gate (NOTES "TP4"): each saved run goes to `act_training.json` for Streak (the link's
sixth slot) and its steady minutes to `training_vo2_0..2.json` for X Run's VO2max; the Plan screen shows
X Run's VO2max from `vo2max.json` (and, in a plan, the figure first seen in it, `plan.json`'s `"vo2s"`).
Treadmill sessions (16 November 2026, Jon; NOTES "Treadmill sessions"): the main menu's Treadmill switch now applies to
today's planned session too (it was outdoors only, brief decision 9, now reversed), as X Run's treadmill free run does
(cadence-derived speed and distance, no GPS, the console's distance after Save), with the belt **assumed to be at each
step's designated speed** (`SessionMeta::beltMmps`, set by `PlanBuilder`): such a step's speed and distance come from
that, so a distance step ends by itself after distance / speed; easy, warm-up, cool-down and trial-effort steps use the
cadence estimate; open steps stay lap presses; speed alerts are off on a treadmill; a treadmill trial or race never
recalibrates the paces. Targets show as belt speeds (`PlanText::beltTarget`).
TP6, the glance, is built and at its gate (NOTES "TP6"): the app leaves `../SharedData/HybridX/training_today.json`
(`TodayFile`, `TodayBuild`; written at the end of `updateToday`) and the glance `HXTrainingGlance`
(`Software/Libs/Glance`, `Apps/HXTrainingGlance-CMake`; its own listing, "X Training Glance", development App ID
`C4B5BAD6DC827E16` until the portal issues one) reads it: two lines and a strip of seven pips, not the brief's three
lines (60 px; Streak NOTES S4.2). Text and filled rectangles only; letters only in the 18 and 20 point faces.
TP8 (20 November 2026, Jon's request after a thorough check of the app; built, simulator-checked, ships in 1.2.0): how a
session kept to its paces and how the runner felt (NOTES "TP8"). `Core/SessionReview` works out time in band plus direction (the
gauge's own zone, a second at a time; a short rep by its average), the **Feel** screen follows Saved for a planned session that
counted (Fresh, Good, Steady, Tired, Spent, or skip), `Core/ReviewLog` keeps the last 24 with the feel in `reviews.json`, Saved and
the summary's **How it went** face show it, **Plan, L2: Form** shows the last eight, and after **three judged sessions in a row
below 60% in band** Today speaks (`Core/ReviewInsight`): too slow offers to hold the plan (`PlanRules::easeNextWeek`, once a week,
with the repeat limits), too fast only says so; an answer needs three new sessions before the next. Not in the FIT file or the
link. The pre-release review's fixes (a plan was settled retroactively; the clock floor; the Changes menu after a skip) are in NOTES.
- **Docs:** brief, architecture, phases (TP0-TP8): `hybridx-training/docs/HYBRIDX_TRAINING_BRIEF.md`;
  the pace model, sessions and the three plans: `PLANS.md`; the independent engineering and
  coaching review: `REVIEW.md`; decisions, verified SDK facts and the TP1 plan: `NOTES.md`.
  Read the brief, `PLANS.md` and `NOTES.md` at the start of each Training phase, and work only
  on that phase.
- **Rules:** the same standing rules as Race apply. Also:
  - never derive paces from X Run's VO2max (a different scale: `hybridx-run/docs/RACE_PREDICTIONS.md` §4.3),
    and never show the internal fitness figure beside it;
  - sessions are minutes at an intensity, capped per level (`PLANS.md` §3.3); easy steps alert
    for "too fast" only;
  - the plans' content will live in `Tools/Plans/*.plan` (text) and a generated header: change
    the text, never the header;
  - the paces and limits are checked against Daniels' book (4th edition, Jon's copy; NOTES "Daniels'
    book"): every row of his Tables 5.1-5.3 is in `Tests/Host/fixtures/daniels_vdot.csv`, and
    `DanielsTest` holds the model to them; change the model only with that test passing.
- **Layout (TP2):** X Run's app copied (`REVIEW.md` E1): `Software/Libs/Core` is X Training's
  plan core; `Libs/RunCore` is X Run's core (run statistics, form, treadmill); `Libs/App` the
  service, with the plan in `loadConfig`, `loadPlan`, `updateToday`, `startPlannedSession` and
  `recordPlannedRun`; `Libs/Link` a copy of `hybridx-link` (checked); the GUI
  `Apps/LVGL-GUI`; the watch build `Apps/HybridXTraining-CMake`. Phone settings: the 15 fields
  in `Resources/app-manifest.json` and `AppConfigFields.cpp` (CI checks they agree).
  `Libs/RunCore`'s window builder and codec and `Libs/App`'s `SafeFile` are **copies of X Run's**
  (the Run link, TP4): edit X Run's, then `hybridx-training/Utilities/check-vo2-link-copies.sh --sync`
  (CI checks they match).
- **Watch builds come from CI**, as for the others. Tags `training-vX.Y.Z`. App folder
  `HybridXTraining`; App ID `C790FB2FDF322688` (portal-issued, 16 November 2026; the development
  one was `6E050D707D4D2D32`). The store package: `Utilities/pack-store-zip.sh` (CI artifact
  `training-store-zip`, a dry run until a `training-v*` tag; the tag and the upload are Jon's),
  previews `docs/experiments/store_previews.sh` (nine, 1.1.0), images `docs/store/` (Cadence colourway), the paste-ready
  listing `docs/store/LISTING.md`, `CHANGELOG.md`, and the listing's text in `hybridx-link/docs/STORE_RELEASE.md`.
- **Commands:**
  - host tests: `cmake -S hybridx-training/Tests/Host -B hybridx-training/build-tests && cmake --build hybridx-training/build-tests && hybridx-training/build-tests/hybridx-training-host-tests`
    (`ctest --test-dir hybridx-training/build-tests` also checks the generated plan header);
  - after editing a plan file: `python3 hybridx-training/Tools/Plans/gen_plans.py`, then
    `XTRAINING_UPDATE_GOLDEN=1 hybridx-training/build-tests/hybridx-training-host-tests --gtest_filter='Golden.*'`
    and read the diff of `Tests/Host/golden/` (`Tools/Plans/README.md`);
  - the plans as a PDF for review (the plan files, the nine golden plans, the paces and caps; needs
    reportlab): `python3 hybridx-training/Tools/review_pdf/make_review_pdf.py` (writes
    `hybridx-training/docs/PLANS_REVIEW.pdf`; run it again after any plan change);
  - a plan for any runner: `hybridx-training/build-tests/plan_print --plan half --5k 22:00 [--half 1:45:00]
    [--level 2] [--days tue,wed,fri,sun] [--long sun] [--race 2027-03-28] [--not-recent] [--hr] [--distance]`;
  - a watch compile check of the core: `arm-none-eabi-g++ -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard
    -mthumb -std=c++17 -fno-exceptions -fno-rtti` on `Software/Libs/Core/Sources/*.cpp` (NOTES "TP1");
    of the whole app: the recipe in Trail Quest's NOTES ("Toolchain notes") with
    `hybridx-training/Software/Apps/HybridXTraining-CMake` into `hybridx-training/build/arm`;
  - simulator: `hybridx-training/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its `build/`;
    run `build/bin/HybridXTrainingSimulator`; keys 1-4 are L1, L2, R1, R2);
  - today's planned session end to end, with the FIT file and the activity link checked:
    `docs/experiments/sim_plan.sh [shots-dir]` (`WEEK=n`, `STEP_SECS=n`, `PLAN=2`; about 2 minutes;
    `STEP_SECS=50` runs 11 minutes, past X Run's warm-up, and leaves `training_vo2_0.json`; needs
    Xvfb, xdotool, ImageMagick, fitdecode); a saved file alone: `docs/experiments/fit_plan_report.py <file.fit>`.
  - the screens (TP3 to TP5) on pretend watches, by key presses: `docs/experiments/capture_screens.sh
    [out-dir] [scenario ...]` (20 scenarios, into `docs/screens/tp3-*.png`, `vo2` into `tp4-*.png`, and
    `offer pause ask changes` into `tp5-*.png`; give an absolute out-dir; about 10 minutes; it replaces
    `Software/Output`); a 5K time trial end to end, with the service's decision: `docs/experiments/sim_trial.sh`
    (about 20 minutes);
  - the plan's memory as scenarios (TP5): `hybridx-training/build-tests/plan_sim [n]` (the golden
    `Tests/Host/golden/plan_sim.md`: `XTRAINING_UPDATE_GOLDEN=1 ... --gtest_filter='PlanRules.Golden*'`
    after a rule changes, then read the diff);
  - the session review and the suggestion (TP8) on pretend watches with a seeded `reviews.json`, by key presses:
    `docs/experiments/sim_review.sh [shots-dir]` (about 3 minutes: two slow sessions ask nothing; three slow and tired: Today asks,
    Yes holds the plan, Not now does not; Form); a whole session through the real engine with the Feel screen answered:
    `REVIEW=1 FEEL=tired docs/experiments/sim_plan.sh [shots-dir]` (an easy run for just over half its time, about 20 minutes);
    `hybridx-training/build-tests/review_print <reviews.json> [--expect-...]` reads and checks the file, `--make <out> <date:in:fast:feel>...` seeds one;
  - the text-fit audit (the plan's screens with their widest text, measured with LVGL, clear of
    the bezel arcs and never cut): `docs/experiments/audit.sh` (about 30 seconds; after any change
    to a screen's text or layout, or to the plans' words).
  - a treadmill session in the simulator (the plan's session with the Treadmill switch on, then the distance screen
    answered): `TREADMILL=1 docs/experiments/sim_plan.sh [shots-dir]` (about 3 minutes; `TREAD_TENTHS`, `TREAD_FINE`,
    `TREAD_SKIP=1` as X Run's; `REPS_BY_DISTANCE=1`; `AUTO=1 WEEK=2` lets the 400 m reps and jogs end by themselves,
    about 22 minutes), its `.fit` checked by `docs/experiments/fit_treadmill_plan_report.py <file.fit> --log <log>
    [--entered M] [--link act_training.json]` (treadmill sub-sport, no positions, and each designated lap = belt speed x time);
    a free run with the switch on: `docs/experiments/sim_treadmill_free.sh [seconds] [shots-dir]`;
  - the glance (TP6; the simulator cannot run glances): every state drawn from the real layout code,
    `UNA_SDK=... python3 hybridx-training/docs/experiments/glance_preview.py hybridx-training/build-tests/glance_preview
    <out.png>` (`--store hybridx-training/Resources/Glance/previews` writes the listing's four previews); the file the
    app wrote, read with the core's reader and the state the glance shows for a date:
    `hybridx-training/build-tests/today_print <training_today.json> [yyyymmdd] [--expect State]` (`sim_plan.sh` and
    `sim_trial.sh` run it before and after a session); its package: `Utilities/pack-store-zip.sh --glance` (CI artifact
    `training-glance-store-zip`, a dry run without `--expect-version` until the glance has its portal ID); a local watch
    compile check of the glance: Trail Quest's recipe with `hybridx-training/Software/Apps/HXTrainingGlance-CMake`
    into `hybridx-training/build/arm-glance`; its store images: `hybridx-link/Tools/Brand/store_images.py training-glance`.

## X Energy (`x-energy/`) — SL5 built (the store release); at Gate SL5
A fourteenth app (24 November 2026; first scoped as "X Sleep", named **X Energy** by Jon):
automatic sleep and nap tracking, rest, and an all-day **Energy** score (0 to 100; Garmin's Body
Battery idea, never that name), tied to the family's training load. **Gate SL0 passed**
(5 December 2026): the Energy Probe (`Tools/Probe`), a resident logger, ran 11 nights on Jon's watch;
full logging costs about 0.1-0.2 mA (about 7 days a charge instead of 9); no beat-to-beat HRV on the
watch; heart rate floors at 40 bpm; the touch sensor cannot tell off-wrist, the arm's micro-movement
can (NOTES "Gate SL0: the week", "Off the wrist"). Jon said go (5 December 2026): daytime heart rate
every second with a Battery saver setting, the score called **Energy**, an 8-hour default sleep need,
an optional check-in, and his logs as test data. **SL1, the pure core, passed its gate** (5 December
2026, NOTES "SL1" and "The SL1 gate"): Jon agreed his week's nights, naps, Energy and readiness
(`docs/review/day-*.png`, `Tests/Host/golden/probe_week.md`) with no constant changed. **SL2, the
resident app, is built and at its gate** (5 December 2026, NOTES "SL2"): a Utility that starts at boot,
runs the SL1 core live a minute at a time (`Tracker`), and shows Energy, Last night, Today, Trends, the
check-in and Settings (Battery saver, sleep need); Jon's two weeks: `docs/WATCH_TEST.md`. **Gate SL2**
(11 December 2026, NOTES "Gate SL2: Jon's first week"): five nights on Jon's wrist, live equal to batch;
his `Data/` folder is the fixture `Tests/Host/fixtures/app-week-1` (golden `app_week_1.md`). **SL3, Energy
across the family, is built and at its gate** (NOTES "SL3"): the drain knee (`drainKnee`, 25 points:
Energy never sits at 0); `energy_now.json` (the link's `EnergyNow.hpp`; X Energy its only writer, by
`NowFile.hpp`'s policy); the glance (`Software/Libs/Glance`, `Apps/XEnergyGlance-CMake`, the portal's
App ID `136B65C77CA54C9A`, 11 December 2026); `energy_start`, `energy_end` and `readiness` (session developer fields 20 to
22) in Run, X Training, Race, Trail, Workout and Ride; Energy and Readiness rows in Streak's Your
numbers. Energy's level is one word by fifths (Jon, 11 December 2026): **Drained, Low, Balanced, Energised, Fully
charged** (`HybridXLink::energyLevelWord`, header-only in the link's `EnergyNow.hpp`), on the glance, X Energy's Home and
Streak's row. **SL5, the store release, is built and at its gate** (11 December 2026, NOTES "SL5"): the **Charge** colourway
(lime on night black, sleep lavender; a crescent moon and a bolt), off the family card as Hybrid Clock; untagged builds are
`0.0.0-dev`; Gate SL5 is Jon's week with the final build beside the store's X apps (`docs/WATCH_TEST.md`), then the tag
`energy-v1.0.0` (Jon's) releases both listings. SL4 (HRV) is dropped. **SL6** (proposed 20 December 2026, not agreed; NOTES "SL6"): reference nights, the sleep rules
refined, and an HRV consumer for the SDK's experimental `RR_INTERVAL` (on `main`, in no tag, no firmware producer yet).
- **Docs:** the desk study, the metric catalogue, Gate SL0, SL1, SL2 and the phases: `x-energy/docs/NOTES.md`;
  the probe's step-by-step: `PROBE.md`; the app's two weeks on the wrist: `WATCH_TEST.md`. Read `NOTES.md` at the start of each phase, and work only on it.
- **Rules:** the same standing rules as Race apply. Also:
  - a wellness app: never claim to detect anxiety, sleep apnoea, heart rhythm or illness;
  - never call the score "Body Battery" (Garmin's trademark); raised heart rate at rest is never "stress";
  - no sleep stages (no beat-to-beat HRV on the watch);
  - sleep, rest and naps use heart rate at trust 2 or more only; worn is the arm's micro-movement, never
    the touch sensor;
  - which rules are published (van Hees 2015, Phillips 2017, Edwards) and which are ours is in NOTES
    "SL1"; keep that table true when a rule changes;
  - every recorded night is a test: Jon's probe week is `Tests/Host/fixtures/probe-week` (his consent,
    5 December 2026), with behaviour tests and a golden summary;
  - the watch's printf may not do 64-bit integers; the GUI's queue holds ten messages;
  - the live Tracker must give the batch replay's answers exactly (`TrackerTest`: Jon's week fed a minute
    at a time equals the golden); never change one without the other.
- **Layout:**
  - the core `Software/Libs/Core` (namespace `XEnergy`; pure, no heap): `Minute`, `MinuteBuilder`,
    `Sleep` (wear, inactive, the window, the night), `Day` (naps, rest, raised HR, resting rate),
    `Baselines`, `Energy` (`EnergyConstants`), `Morning` (readiness, debt, SRI), `CheckIn`, `CivilDate`;
    and, live (SL2): `Tracker` (the open span from the frontier F to now, the settles), `Record` (the
    16-byte minute and the ten-day ring), `Recorder` (the files in `Data/`), `StateCodec`, `History`,
    `HeartPlan` (Battery saver), `Text` (the screens' words, header-only);
  - the service `Software/Libs/App` (`Service`, `Commands.hpp`, `AppConfigFields`, SafeFile); the GUI
    `Software/Apps/LVGL-GUI` (as Streak's; anything it uses from the core is header-only); the watch
    build `Software/Apps/XEnergy-CMake` (app folder `XEnergy`, the portal's APP_ID `A2D0E516924D45FE` since 11 December 2026, the development one was `6B7557C2775E08B8`,
    Utility, autostart; tags `energy-vX.Y.Z` through `Software/cmake/energy-version.cmake`;
    `XEnergy_<version>.uapp` from CI, `0.0.0-dev` untagged); icons from `hybridx-link/Tools/Brand/make_icons.py`;
  - `Software/Libs/Link`: a **copy** of `hybridx-link` (edit the original, then
    `hybridx-link/Utilities/check-link-copies.sh --sync`);
  - the probe `Tools/Probe` (app folder `EnergyProbe`, development APP_ID `939CAA3975888E07`, 0.1.0,
    `EnergyProbe_0.1.0.uapp` from CI), with its own core (namespace `EnergyProbe`).
- **Commands:**
  - host tests (the probe's and the app core's, the golden included): `cmake -S x-energy/Tests/Host -B x-energy/build-tests && cmake --build x-energy/build-tests && x-energy/build-tests/x-energy-host-tests`;
    after a rule or constant changes, `XENERGY_UPDATE_GOLDEN=1 x-energy/build-tests/x-energy-host-tests --gtest_filter='Golden.*'` and read the diff;
  - the week through the core: `x-energy/build-tests/energy_replay <Logs dir> [--md out.md] [--csv minutes.csv]`;
    the charts: `python3 x-energy/docs/experiments/review_charts.py minutes.csv x-energy/docs/review` (matplotlib);
    an app's `Data/` folder (Jon's watch): `energy_replay --data <app folder> [...]`;
  - a pretend watch from the probe week: `x-energy/build-tests/make_watch x-energy/Tests/Host/fixtures/probe-week
    <app folder> [--end UTC] [--checkin] [--days N]` (an `--end` inside the week cuts it there);
  - the app's simulator: `x-energy/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its `build/`; run
    `build/bin/XEnergySimulator`; keys 1-4 are L1, L2, R1, R2; the files in `Software/Output`; the arm from
    `Software/Output/sim_motion`: `still`, `moving` or `off`, else still 23:00-07:00). Its clock is moved with
    libfaketime through `LD_PRELOAD` (the `faketime` command forks; see `capture_screens.sh`);
  - the text-fit audit: `x-energy/docs/experiments/audit.sh` (about 30 seconds; after any change to a screen's
    text or layout); every screen on four pretend watches: `capture_screens.sh [out-dir]` (into
    `docs/screens/sl2-*.png`, about 4 minutes; Xvfb, xdotool, ImageMagick, libfaketime); a live recording with a
    restart: `sim_run.sh [work-dir]` (about 6 minutes);
  - the app on the watch's compiler: Trail Quest's recipe with `x-energy/Software/Apps/XEnergy-CMake` into
    `x-energy/build/arm-app` (not `build/arm`, the probe's);
  - the core on the watch's compiler: `arm-none-eabi-g++ -mcpu=cortex-m33 -mfpu=fpv5-sp-d16 -mfloat-abi=hard
    -mthumb -std=c++17 -fno-exceptions -fno-rtti -c` on `x-energy/Software/Libs/Core/Sources/*.cpp`
    (with `-I` the Core and Link headers);
  - the glance (SL3; the simulator cannot run glances): every state from the real layout code,
    `UNA_SDK=... python3 x-energy/docs/experiments/glance_preview.py x-energy/build-tests/glance_preview <out.png>`;
    a local watch compile check: Trail Quest's recipe with `x-energy/Software/Apps/XEnergyGlance-CMake` into
    `x-energy/build/arm-glance`; `sim_run.sh` also checks the `energy_now.json` the app writes;
  - the store (SL5): the packages `x-energy/Utilities/pack-store-zip.sh [--glance] [--expect-version X.Y.Z]` (CI artifacts
    `energy-store-zip` and `energy-glance-store-zip`, dry runs until an `energy-v*` tag); the app's previews
    `x-energy/docs/experiments/store_previews.sh [--recapture]` (eight, cut from `docs/screens/sl2-*.png`); the glance's
    `glance_preview.py ... --store x-energy/Resources/Glance/previews`; the images `hybridx-link/Tools/Brand/store_images.py
    energy energy-glance`; the listing and Jon's steps `x-energy/docs/store/LISTING.md`; `x-energy/CHANGELOG.md`;
  - the probe: its simulator `x-energy/Tools/Probe/Software/Apps/LVGL-GUI/simulator` (`TZ` moves its local
    time; `docs/experiments/probe_screens.sh`, `night_check.sh`); its logs: `python3
    x-energy/docs/experiments/probe_report.py <Logs dir> [--md out.md]`; a local watch compile check:
    Trail Quest's recipe with `x-energy/Tools/Probe/Software/Apps/EnergyProbe-CMake`.
  - host tests: `cmake -S x-energy/Tests/Host -B x-energy/build-tests && cmake --build x-energy/build-tests && x-energy/build-tests/x-energy-host-tests`;
  - simulator: `x-energy/Tools/Probe/Software/Apps/LVGL-GUI/simulator` (a Ninja build in its `build/`;
    run `build/bin/EnergyProbeSimulator`; keys 1-4 are L1, L2, R1, R2; files in
    `x-energy/Tools/Probe/Software/Output/Logs`). `TZ` moves its local time, which is how a night's
    start and end are tried without waiting (NOTES "Gate SL0");
  - the logs Jon sends back: `python3 x-energy/docs/experiments/probe_report.py <Logs dir> [--md out.md]`;
  - a local watch compile check: Trail Quest's recipe with `x-energy/Tools/Probe/Software/Apps/EnergyProbe-CMake`
    into `x-energy/build/arm`.

## Hybrid Clock (`x-clock/`) — the watch face; Gates F0 and F0b and phases F1 and F2 done; the first store release (1.0.0, F4) is prepared
**Hybrid Clock** (Jon, 2 December 2026; first called X Clock): the face for the UNA Watch, in the HybridX brand (Space Grotesk
for headers, Anton for the headline, the blade X as the colon). Code stays in `x-clock/`; the shown name is "Hybrid Clock",
the app folder `HybridClock`, the portal's App ID `31E3682E63589904` (4 December 2026; the development one was `F065DA9CE845FB7A`).
**The store release** (4 December 2026): tags `clock-vX.Y.Z` (`Software/cmake/clock-version.cmake`; untagged builds are `0.0.0-dev`), the package
`x-clock/Utilities/pack-store-zip.sh [--expect-version X.Y.Z]` (CI artifact `clock-store-zip`, a dry run until a `clock-v*` tag), `Resources/app-manifest.json`
(type clockface), the previews `docs/experiments/store_previews.sh` (seven, from the demo states), the images `docs/store/` (the Pulse colourway, from
`hybridx-link/Tools/Brand/store_images.py clock`), the paste-ready listing and Jon's steps `docs/store/LISTING.md`, `CHANGELOG.md`, and the section in
`hybridx-link/docs/STORE_RELEASE.md`. The tag and the portal upload are Jon's. **`x-clock/docs/DESIGN.md` is the look-and-voice
contract and `NOTES.md` has the decisions and what is verified.** Layout: `x-clock/Software/Libs/Core` (pure; header-only for
what the GUI uses: `FaceView.hpp`, `Demo.hpp`), `Libs/App` (service), `Apps/LVGL-GUI` (the screen, `gui/Palette.hpp` on the
watch's grid), `Apps/HybridClock-CMake`; the probe stays in `Tools/Probe`. Fonts and the X image are **generated and
committed** (`Software/Apps/LVGL-GUI/assets/gen_assets.py`; needs `pip install pillow fonttools pypng lz4` and Node).
**F5, Energy on the face** (21 December 2026; NOTES "F5"; 1.1.0, prepared for the store with X Energy 1.0.1, which writes the need; tags `clock-v1.1.0` and `energy-v1.0.1` are Jon's; STORE_RELEASE.md "Hybrid Clock 1.1.0 and X Energy 1.0.1"): with X Energy, a gauge at six o'clock,
last night in the VO2max row's place on a morning (readiness, time asleep, the shortfall against the `"need"` X Energy
now writes), and TIME FOR REST (rule 4a) when Energy is drained; `make_face_family` morning, drained, stale and charging
for `sim_face.sh`. Commands:
host tests `cmake -S x-clock/Tests/Host -B x-clock/build-tests && cmake --build x-clock/build-tests && ctest --test-dir
x-clock/build-tests` (two binaries: `x-clock-host-tests` for the probe, `hybrid-clock-host-tests` for the face); the simulator
`x-clock/Software/Apps/LVGL-GUI/simulator` (Ninja, `build/bin/HybridClockSimulator`; `HYBRIDCLOCK_DEMO=n` draws a demo state);
every demo state captured (and every pixel checked against the panel's grid): `x-clock/docs/experiments/capture_face.sh [out-dir]`; the live face on pretend watches with the real service and files, its voice, light and flourish checked: `x-clock/docs/experiments/sim_face.sh [scenario] [out-dir]` (`make_face_family`; `SIM_TZ` moves the hour); the text-fit audit, pixel by pixel with the real fonts, after any change to text, font or layout: `x-clock/docs/experiments/audit.sh`; the cold start's order (the GUI's own clock before the service's, one family read; 1.0.1, NOTES "Loading faster"): `x-clock/docs/experiments/load_check.sh [scenario]`; a local watch compile check as the others,
with `x-clock/Software/Apps/HybridClock-CMake` into `x-clock/build/arm-face`. **The GUI keeps its own clock** (the service is
sometimes dead for an hour after another app runs). Below: the Clock Probe's history, which settled what a face can do.

### The Clock Probe (Gates F0 and F0b)
A fifteenth app (27 November 2026): a watch face for the UNA Watch that shows the HybridX family's data.
The concept (26 November): the rim is the week, seven segments, each graded by that day's activity; the time
in rectangles; a one- or two-word headline that speaks only when a rule fires; form from Streak's model. Jon's
wishes (27 November): **VO2max progression** (X Run's `vo2max.json`), **today's plan if X Training is
installed** (its `training_today.json`), and **the ring of seven segments graded none, low, high**
("activity level" is not yet defined: the family's training load, the watch's all-day activity, or both;
NOTES "Jon's wish list"). **Gate F0, the Clock Probe, ran on Jon's watch (27 to 29 November; NOTES "Gate F0:
results")**: an LVGL face works, reads and lists the shared folder, writes its own, and is ticked at 10 a second
even in the dark; wrist events fire on any arm movement; the wrist's battery cost is not seen but not excluded; the
face was stopped by the kernel at both X Training sessions seen (Friday, Monday) and at one of three X Workout sessions
(Sunday evening), never at X Run (one), and it always starts again by itself: not one app, cause unknown. **Gate F0b
(29 November; probe 0.2.0; ran on Jon's watch 29 Nov to 2 Dec, NOTES "Gate F0b: first results"): a face CAN light the screen
on a raise by asking: the kernel accepted every request, the battery peaks agree (to 43 mA, none above 14 mA without a request),
and Jon says "Lift to raise works well":** a raise did not light the screen
because the probe never sent `RequestBacklightSet` (the SDK's own apps do, on every `WRIST_MOTION`); 0.2.0 asks, debounced,
by day (`light.txt`), never in quiet hours, never while another app is in front, and reads the battery once a second for 10 s
after a light (a "control" window on light-off days) to see whether the screen really drew power. Whether the kernel honours
a face's request is the open question; NOTES "The backlight on a raise" and "Gate F0b: built". Activity level: Jon wants it
adjustable, relative to fitness and not heart rate alone for lifting (NOTES "The activity-level decision"; rule proposed, not
agreed). **No face is built and no design is decided.** It is independent of the other apps but reads their shared files.
- **Docs:** phases (F0-F4), findings, what is verified and what is not, the wish list: `x-clock/docs/NOTES.md`;
  Jon's step-by-step for the probe: `PROBE.md`. Read `NOTES.md` at the start of each phase, and work only on
  that phase.
- **Rules:** the same standing rules as Race apply. Also:
  - a face has one screen and **no buttons or touch** (the kernel owns them); every shipped SDK face is
    TouchGFX, and whether an LVGL face is accepted is what F0 finds out;
  - **a face's service leaves when its GUI goes**, and the GUI's queue holds ten messages and is drained only
    while on screen: send snapshots, never deltas, and re-send everything when the GUI resumes
    (`Docs/writing-a-clockface.md`);
  - subscribe to nothing the face does not draw (a `HEART_RATE` subscription keeps the optical sensor
    powered); the screen is an LCD with a backlight, so dark pixels are assumed to save no power;
  - the family's readers are **copies**: change the original, then sync. Never read X Weigh-in's weight log, and
    never log the wearer's height or weight.
- **Layout:** `Tools/Probe` as X Energy's: the pure core `Software/Libs/Core` (header-only where the GUI uses
  it: `ProbeView.hpp`, `CivilDate.hpp`, `Fixed.hpp`), the service and messages `Software/Libs/App`, the GUI
  `Software/Apps/LVGL-GUI` (one screen), the watch build `Software/Apps/ClockProbe-CMake` (`APP_TYPE
  Clockface`; app folder `ClockProbe`). F0b's pure parts are `LightPolicy.hpp` (`light.txt`: `on|off|auto [timeoutMs
  [quietFrom [quietTo]]]`, the decision and its order), `LightLog.hpp` and `CurrentBurst.hpp`. Copies: `Libs/Link` (`hybridx-link/Utilities/check-link-copies.sh`),
  `Libs/Training` and `Libs/Vo2` and Streak's `TreeFileSystem` for the tests (`x-clock/Utilities/check-copies.sh
  [--sync]`; CI checks both).
- **Watch builds come from CI**, as for the others (`ClockProbe_0.2.0.uapp` in `watch-apps`). Development
  APP_ID `D3D9144125A884DD`; the probe is never for the store.
- **Commands:**
  - host tests: `cmake -S x-clock/Tests/Host -B x-clock/build-tests && cmake --build x-clock/build-tests && x-clock/build-tests/x-clock-host-tests`;
  - the text-fit audit (every row's worst case, measured with the real font against the disc):
    `python3 x-clock/docs/experiments/audit.py x-clock/build-tests/worst_rows`;
  - the simulator (needs `libsdl2-dev`): `cd x-clock/Tools/Probe/Software/Apps/LVGL-GUI/simulator && cmake -S . -B build -G Ninja && cmake --build build`;
  - a pretend watch in the real format, dated to today (`make_family`, built with the host tests):
    `x-clock/build-tests/make_family <dir>/SharedData [full|noplan|empty|none|bad]`;
  - the probe on a pretend watch, with screenshots, three key-press wrist raises and its own log checked:
    `x-clock/docs/experiments/sim_probe.sh [scenario] [out-dir]` (`MINUTE=1` waits through a minute row;
    needs Xvfb, xdotool, ImageMagick; keys: `5` raises the wrist, Escape stops it as USB mode does). F0b: it writes
    `light.txt` (`LIGHT_TXT="off"` a light-off day, `LIGHT_TXT="on 3000 22 6" SIM_TZ=UTC-6` the quiet hours) and checks the
    mock kernel received the request; the simulator has no battery current, so the 10 s window falls back (`burst_failed`);
  - the logs Jon sends back: `python3 x-clock/docs/experiments/probe_report.py <Logs dir> [--md out.md]`;
  - a local watch compile check: Trail Quest's recipe ("Toolchain notes") with
    `x-clock/Tools/Probe/Software/Apps/ClockProbe-CMake` into `x-clock/build/arm`; icons:
    `python3 x-clock/Tools/Probe/Resources/make_icons.py`.
