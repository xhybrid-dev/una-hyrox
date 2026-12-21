# The X family on the UNA store: the release

Written 3 November 2026 (phase P). It follows X Weigh-in's release (`x-weighin/docs/SUBMISSION.md`,
the portal's rules it taught) and the SDK's portal route (`una-sdk/Docs/deploy.md`).

**What goes up:** seven new listings and one update. (Hybrid Clock, the watch face, joined on 4 December 2026: its section is below.)
- The apps: **X Streak, X Run, X Trail, X Workout and X Ride** (1.0.0).
- Two glances, each on its own listing because one listing installs one `.uapp`:
  **X Streak Glance** and **VO2max Glance** (1.0.0).
- An update: **HybridX Race 1.1.0**. It is on the store at 1.0.0, from before the family.

**9 November 2026:** Jon created the seven listings, and their App IDs are in every place that
names them (release-day step 2, done). Each CHANGELOG now has 1.0.0 (Race 1.1.0), dated
9 November. CI still builds each package as a dry run on every push: the binaries say
`0.0.0-dev` until their tags. **What is left needs Jon:** the tags (step 3), then the check and
the uploads (steps 4 to 7).

**Checked on 9 November**, before the tags: all eight binaries were built locally as their tags
will build them (`-DBUILD_VERSION=1.0.0`, Race `1.1.0`), and each packager was run with
`--expect-version`. Each passed:
- the portal form;
- both SDK validators;
- the App ID matching in every place (`app_merging.py` logs it in each binary);
- the release checks.

Those local zips are compile checks (Ubuntu's compiler and stubs), never for upload. **Only
the zips CI builds from the tags go to the portal.**

## Where things stand

| Listing | Package (CI artifact) | Tag | App ID |
|---|---|---|---|
| X Streak | `HybridXStreak-<v>.zip` (`streak-store-zip`) | `streak-v1.0.0`, ..., `streak-v1.2.0` (23 November) | the portal's `BF63291BD26E20AC` |
| X Streak Glance | `Glance/HXStreakGlance-<v>.zip` (`streak-store-zip`) | the same tag | the portal's `BC8BFA0808314DB6` |
| X Run | `HybridXRun-<v>.zip` (`run-store-zip`) | `run-v1.0.0` | the portal's `D0A3ADE4AF694DB2` |
| VO2max Glance | `Glance/HybridXRunGlance-<v>.zip` (`run-store-zip`) | the same tag | the portal's `A38E5C0975D2394A` |
| X Trail | `HybridXTrail-<v>.zip` (`trail-store-zip`) | `trail-v1.0.0`, `trail-v1.0.1`; the update is `trail-v1.1.0` (`hybridx-trail/docs/SUBMISSION.md`) | the portal's `1C83FDDE4EA3C880` |
| X Workout | `HybridXWorkout-<v>.zip` (`workout-store-zip`) | `workout-v1.0.0` | the portal's `B9171EBAF7066A30` |
| X Ride | `HybridXRide-<v>.zip` (`ride-store-zip`) | `ride-v1.0.0`, ..., `ride-v1.1.0`; the update is `ride-v1.1.1` (13 December) | the portal's `58F141AE44428F51` |
| X Training (new) | `HybridXTraining-<v>.zip` (`training-store-zip`) | `training-v1.0.0` (published; the update is `training-v1.1.0`) | the portal's `C790FB2FDF322688` |
| X Training Glance (later, TP6) | `Glance/HXTrainingGlance-<v>.zip` (`training-glance-store-zip`, a dry run for now) | with X Training 1.1.0 | not yet: the development `C4B5BAD6DC827E16` until Jon creates the listing |
| Hybrid Clock (new, a watch face) | `HybridClock-<v>.zip` (`clock-store-zip`) | `clock-v1.0.0` | the portal's `31E3682E63589904` (Jon, 4 December 2026) |
| HybridX Race | `HybridXRace-<v>.zip` (`race-store-zip`) | `v1.1.0` and `apps-v1.1.0` | the portal's `5C4D6F49335E5E17` |

Each zip holds four things: the `.uapp`, `app-manifest.json`, `icon.png` and `previews/`.
They are made by the app's own `Utilities/pack-store-zip.sh` (`--glance` for a glance). That
script refuses to write a zip if:
- the manifest is not in the portal's form: the nine activity keys must be there, and there
  must be no `previews` key;
- either SDK validator fails;
- the APP_ID differs between the CMake file, the manifest and the simulator;
- on a tag, the binary's version is not the tag's, or the ID is still the development one.

The previews (480 × 480) come from the simulator. Each app's
`docs/experiments/store_previews.sh` runs its own walkthrough and keeps the screens. A
glance's previews come from `glance_preview.py --store`, because the simulator cannot run
glances.

## Images (9 November 2026)

The family is in the HybridX brand. Each app has its own colourway, tied together by the blade X,
Anton and Space Grotesk, and HYBRIDX.CLUB: `hybridx-link/Tools/Brand/README.md`.

- **The icons:** one family, a disc in each app's colour with its glyph. They are in each `.uapp`
  (60 and 30 px, the watch's colours) and each zip's `icon.png`. The 1024 px masters are in
  `hybridx-link/docs/brand/icons/`, and each glance has its own store icon.
- **The gallery:** each listing's `docs/store/`:
  - `01-banner.png` (1920 × 1080) is the first image;
  - then four square feature cards and the family card (1080 × 1080);
  - a glance's set is in its app's `docs/store/glance/`.
- **The whole family:** `hybridx-link/docs/brand/family-banner.png`.
- **The previews** in the zips stay the 480 px simulator screens, which the portal accepted for
  Weigh-in.

**Check with UNA once:** the gallery shows UNA's own watch render (with its logo), from the SDK's
Figma pack. Their trademark notice allows "for UNA Watch" as a nominative reference. A line to
UNA confirms device renders in store art are welcome.

## The release day (about an hour of Jon's time)

1. **Create the seven listings on the portal.**
   - Sign in at apps.unawatch.com.
   - For each listing below, in this order: X Streak, X Streak Glance, X Run, VO2max Glance,
     X Trail, X Workout, X Ride.
     - Choose **Add New**.
     - Enter the **Name** and the **Short description** from its section below.
     - Choose **Generate**, then copy the **App ID** (16 characters, 0-9 and A-F).
   - Race needs nothing here: its listing exists.
2. **Send Claude the seven App IDs, saying which is which.** Claude then:
   - puts each ID in its places (the app's `CMakeLists.txt`, its `Resources/app-manifest.json`
     and its simulator's `CMakeLists.txt`; a glance's in its CMake file and
     `Resources/Glance/app-manifest.json`);
   - turns each CHANGELOG's "Unreleased" into the version, and pushes.

   CI then builds every package again: still dry runs, but now with the real IDs.
3. **Make the tags on GitHub.** Claude's session cannot push tags. For each tag:
   1. Open the repository, then **Releases** (right-hand column), then **Draft a new release**.
   2. **Choose a tag:** type the tag and choose **Create new tag on publish**.
   3. **Target:** the branch Claude names, at its newest commit.
   4. **Title:** e.g. "X Ride 1.0.0".
   5. Choose **Publish release**.

   The tags: `streak-v1.0.0`, `run-v1.0.0`, `trail-v1.0.0`, `workout-v1.0.0`, `ride-v1.0.0`,
   and for Race both `v1.1.0` and `apps-v1.1.0` (on the same commit).
4. **Wait about ten minutes** for *Watch builds* on each tag (the **Actions** tab). On each
   tag's run page, download its `*-store-zip` and, once, **watch-apps**.
5. **Check the exact binaries once, by USB.**
   - Copy each `.uapp` from the zips into its folder on the watch (`Apps/HybridXStreak/` and so
     on, as in `FAMILY_WATCH_TEST.md` section 2). Delete the old `.uapp` there; keep the data
     files.
   - Power-cycle the watch.
   - Do the short family test: one session in Ride or Workout, then open Streak (its "+1" and
     the Training load screen), and look at both glances.
6. **Upload the apps first, then the glances,** which need their apps. For each listing:
   1. Open its **Version** tab and choose **Upload New**.
   2. Choose the zip itself, not its contents.
   3. Choose **Release**, then **Confirm and Publish**.

   Race's update goes on its existing listing's Version tab.
7. **Install from the store** through the UNA app on the phone.
   - Before that, remove the USB copies (the `.uapp` files only).
   - Check that the phone shows Streak's and Run's settings screens.
   - Then repeat step 5's short test.

**If the portal refuses a zip:** send Claude its message, word for word. Weigh-in's first
refusal named every key it wanted. The fix goes in, a patch version is tagged (for example
`ride-v1.0.1`), and that zip is uploaded instead.

---

## Store text (drafts, Jon to edit)

House style, as Weigh-in's:
- each listing names the family once ("Counts in X Streak");
- a glance says it needs its app;
- nothing is claimed that the code does not do.

The short description is what the portal asks for at **Add New**. The longer description goes
on the listing.

### X Streak

**Short description:** A weekly training streak for the X family of apps, with your fitness,
fatigue and form from their heart rate.

**Longer description:**

> Set a weekly target and keep the streak going.
>
> - Sessions saved by **X Run, X Trail, X Ride, X Workout, X Training and HybridX Race** count by
>   themselves:
>   open Streak and they are there (from 1.1.0, X Training's too). Anything else you did can be
>   logged by hand, today or yesterday.
> - Every week you hit your target is a step up the mountain: five summits, from Arthur's Seat at
>   4 weeks to Everest at two years, and badges at 10, 50, 100 and 250 sessions.
> - Miss a week? Shields, earned every four good weeks, save the streak.
> - **Training load:** each session's heart-rate score becomes your fitness, fatigue and form,
>   with a word for where you are (Fresh, Steady, Building or Overreaching) after two weeks.
> - **Form up front:** a second Home page with your form, fitness and fatigue, one press from
>   the mountain, or open straight onto it.
> - **Graphs:** your fitness and fatigue over 12 weeks on one graph, your form, and your daily
>   load.
> - **Your week, by sport:** time, sessions and distance from every X app, kind by kind, beside
>   last week's.
> - **Your numbers:** today's session from X Training, your VO2max from X Run and your weight
>   trend from X Weigh-in, in one place.
> - Choose your target, the day your week starts, what counts, the shortest session and one
>   per day, in the UNA app.
> - Add **X Streak Glance** to see your week on the glances screen.
>
> Made by HybridX.

**Facts checked against the code:**
- **What it reads:** the family's summaries, `LinkReader` and the `kSlotPaths` slots. Manual logs
  are for today or yesterday (Log a session).
- **Summits** are Arthur's Seat (4 weeks), Snowdon (12), Ben Nevis (26), Mont Blanc (52) and
  Everest (104), then a repeat ascent every 52 weeks. The session badges are at 10, 50, 100
  and 250. Both are in `Core/Header/Summits.hpp`.
- **Shields:** one per four achieved weeks, at most two (CHANGELOG).
- **Training load** is `LoadHistory.hpp`: 42 and 7 days. The word shows after 14 days of
  history (`kWarmUpDays`); the bands are provisional.
- **The phone settings** are the five `configFields`, checked against `AppConfigFields` by the
  packager.
- **By sport and Your numbers** (Streak NOTES "S7", 22 November 2026; in 1.2.0): `WeekTotals` and
  `FamilyReader`, the screens `SportScreen` and `NumbersScreen`. Each Your numbers row says which
  app fills it until that app has left its file.
- **Graphs** (Streak NOTES "S8", in 1.2.0): `GraphScreen`, from R1 on Training load; 12 weeks of
  fitness and fatigue, form, and 4 weeks of daily load.
- **Form up front** (Streak NOTES "S9", in 1.2.0): `FormHomeScreen`, the "Opens on" setting
  (`opensOnLoad`, the sixth `configField`), the glance's "Banked. Form +14".

**Not claimed:**
- that UNA's own apps count: Streak cannot read their folders on a watch;
- reminders: nothing runs on a schedule on this platform.

### X Streak Glance

**Short description:** Your X Streak week on the glances screen. Needs the X Streak app.

**Longer description:**

> See your streak without opening an app.
>
> - Your streak in weeks, this week's sessions against your target, and what is next: the
>   next summit, "Banked" once the week is done, or how many more you need and the days left.
> - Once Streak has two weeks of history, your form, whether the week is on track or banked.
>
> **Needs the X Streak app**, which counts your sessions. The glance shows what the app has
> saved, projected to today.
>
> Made by HybridX.

**Facts checked against the code:** `GlanceLayout` and its host tests, including the widths. The
form line shows when on track and after 14 days (`GlanceLayoutTest`). The previews come from the
layout code (`glance_preview.py --store`).

### X Run

**Short description:** Record your runs and get a VO2max estimate worked out on the watch.
Counts in X Streak.

**Longer description:**

> A running app with a VO2max estimate of its own.
>
> - Distance, pace, heart rate, laps and climb with GPS, saved as a run that syncs to the UNA
>   app and Strava.
> - **VO2max**, estimated on the watch from your steady running: pace and gradient against your
>   heart-rate reserve. Your maximum heart rate is entered, or estimated from your age.
>   The figure, its trend, and the runs behind it.
> - **Run detail:** cadence and step length, time in each heart-rate zone, best 1 km, mile and
>   5 km, and how evenly you paced it.
> - **Treadmill mode:** speed and distance from your cadence; enter the console's distance
>   after the run.
> - **Resume later:** pause for a coffee, leave the app, and carry on where you left off next
>   time.
> - Counts in **X Streak**, with its training load. The Saved screen shows your week.
> - Add the **VO2max Glance** to see your figure on the glances screen.
>
> VO2max here is an estimate for tracking your own trend, not a lab test. Made by HybridX.

**Facts checked against the code:**
- the method is in Run NOTES (the ACSM running equation, %HRR ≈ %VO2R, Tanaka);
- the treadmill uses the SDK's `CadenceStrideModel`;
- the detail faces are checked by `fit_detail_report.py` and `fit_form_report.py`;
- the phone settings are the five `configFields`.

**Not claimed:** accuracy against a lab or another watch. That is what the app was built to
find out (Run NOTES).

### VO2max Glance

**Short description:** Your X Run VO2max on the glances screen. Needs the X Run app.

**Longer description:**

> - Your VO2max as X Run shows it, the change at your latest run, and your last 10 runs as bars.
>
> **Needs the X Run app**, which works the figure out; the glance shows what the app has saved.
>
> Made by HybridX.

**Facts checked against the code:** `Libs/Glance`, which reads `vo2max.json`. The previews come
from the layout code.

### X Trail

**Short description:** Follow a GPX route on your wrist, with a buzz when you go off course.
Counts in X Streak.

**Longer description:**

> Run a route without looking at your phone.
>
> - Load a GPX route and see it on a map with you on the line: heading-up or north-up, zoomed
>   in and out with the up and down buttons, from 60 m to 3.5 km around you or the whole route.
> - Off by 20 m or more? A buzz, and an arrow back to the route. "Back on course" when you are.
> - Running the route the wrong way? A different buzz, and an arrow the right way.
> - Turn cues before each turn, distance to go, and an elevation profile for routes with heights.
> - It records the run too, with distance, pace, heart rate and laps, and it syncs to the UNA app
>   and Strava.
> - Counts in **X Streak**, with its training load. Your steady minutes also count towards
>   X Run's VO2max.
>
> **Routes:** copy GPX files to the app's Routes folder with the watch connected by USB. The
> app's "Add routes" shows where: `Apps/1C83FDDE4EA3C880/Routes`.
>
> Made by HybridX.

**Facts checked against the code:** Trail NOTES T3, T3b and T3c (turn cues; the way back;
elevation), `Core/Header/MapZoom.hpp` (nine steps from 60 m to 3.5 km, then the whole route, on
UP and DOWN since 28 October), T4 (off course from 20 m, the wrong way, the folder), and "Run
link". **Corrected for 1.1.0:** 1.0.0's text said "off by 25 m" (that is where the arrow back
appears; the alert was at 50 m) and "300 m to 3 km with one button" (T3b's zoom, replaced before
1.0.0 shipped).

**Not claimed:** routes sent from the phone. The Route Sender is a test and is not part of
this release.

### X Workout

**Short description:** Gym, HIIT and Hyrox-style sessions with timers, sets and heart-rate
zones. Counts in X Streak.

**Longer description:**

> One app for the sessions that are not a run or a ride.
>
> - **Seven kinds:** Free (laps), Strength (sets with a rest timer), EMOM, AMRAP, Tabata,
>   Intervals, and Hyrox-style Circuits of runs and stations.
> - Each step is timed for you: a countdown, three ticks before it ends, and a different buzz
>   for work, rest and done.
> - Heart-rate zones and calories, each step saved as a lap, and strength sets as sets, synced to
>   the UNA app and Strava.
> - Counts in **X Streak** as Strength, Hybrid or Workout, with its training load.
>
> Made by HybridX.

**Facts checked against the code:**
- the kinds are `SessionType` (7);
- the cues are `PlanRunner`, and the buzzes `buzzCue`;
- FIT `set` messages for strength (Workout NOTES W2);
- the link sports in `writeActivityLink`.

**Not claimed:** rep counting (Jon, 2 November 2026: no).

### X Ride

**Short description:** Rides with GPS, auto-pause and laps outdoors, and intervals on the
turbo. Counts in X Streak.

**Longer description:**

> Outdoors or on the turbo.
>
> - **Outdoors:** speed, distance and climb with GPS and the barometer, with heart rate.
>   **Auto-pause** stops the clock at the lights and starts it as you ride off. Auto laps go by
>   time or by distance (1 to 25 km).
> - **Indoors:** time and heart rate, free or as **Intervals** (your work, rest and rounds)
>   or **Tabata**, with a countdown and buzzes.
> - Heart rate from the wrist, or from a strap paired in the watch's settings.
> - Saved as a ride (or an indoor ride) that syncs to the UNA app and Strava.
> - Counts in **X Streak**, with its training load.
>
> Bike sensors (power, cadence, speed) are not yet supported by the watch; Ride will use them
> when they are. Made by HybridX.

**Facts checked against the code:**
- **Auto-pause** is `AutoPause.hpp`, from the SDK Cycling example.
- **Distance laps** are `kAutoLapKm`.
- **The plans** are `RidePlan.hpp`.
- **The sub-sports** are Generic and IndoorCycling (`finish`).
- **Bike sensors:** the SDK connects heart-rate straps only (Gate B0).

**Not claimed:** power, cadence or wheel speed.

### X Training (a new listing, 16 November 2026; 1.1.0 text, 17 November 2026)

**App ID:** `C790FB2FDF322688` (the portal's, Jon, 16 November 2026; in the CMake file, the
manifest and the simulator). **Tags:** `training-v1.0.0` (published), `training-v1.1.0` (the update).
**Package:** `HybridXTraining-<v>.zip` (`training-store-zip`). **Images:** `hybridx-training/docs/store/`, in the
**Cadence** colourway; the paste-ready text and the upload order are in `hybridx-training/docs/store/LISTING.md`
(keep the two in step).

**Short description:** Training plans on your wrist: a 10K, half marathon or VO2max block from
your 5K time, outdoors or on a treadmill. Counts in X Streak.

**Longer description (1.1.0):**

> Your plan, on your wrist.
>
> - **Three plans:** a 10K (10 weeks), a half marathon (12) and a VO2max block (8), each at
>   three levels, on the days you run. Give it a recent 5K time in the UNA app, and a race date
>   if you have one.
> - **Today's session is ready:** its target pace, distance and time, and what it builds. Press
>   R1 and it runs step by step: a pace gauge, a buzz when you drift out of range, lead-in beeps,
>   and each short rep judged on the next step's card.
> - **The plan learns from what you do:** a session you miss is noted. A missed key session takes a
>   later quality session's place, a week you mostly missed is repeated, and a missed long run is
>   offered back the next day. **Changes** moves tomorrow's session to today (or today's to
>   tomorrow), skips a session, pauses the plan, or ends it.
> - **Time trials and races update your paces:** after a 5K time trial or a race the watch works out
>   the 5K it means. Faster times are used from your next run; slower ones, or a big jump, ask first.
> - **On a treadmill too:** with the Treadmill switch on, today's session runs as UNA's treadmill mode
>   does: no GPS, speed and distance from your cadence, and the console's distance asked for after you
>   save. Where a step has a set speed the watch assumes the belt is at it, so a 400 m rep ends after the
>   time that takes; targets show as belt speeds (km/h or mph).
> - **Paces from your 5K:** easy, threshold, interval and repetition, with predicted 10K and
>   half times. Worked out with Daniels' running tables, and checked against them.
> - **This week and the whole plan:** seven days from Monday with their marks, the weeks by
>   phase, and your progress.
> - Records every run as a normal run: GPS (or the treadmill), heart rate, laps (one per step), cadence and
>   step length, and the run detail pages. Syncs to the UNA app and Strava.
> - Counts in **X Streak**, with its training load. Shows X Run's VO2max on the plan screen, and
>   feeds X Run's VO2max with your runs.
>
> Made by HybridX. Training advice is general, not medical: stop if something hurts.

**Facts checked against the code:**
- **Plans and levels:** `Tools/Plans/*.plan`, `PlanBuilder.cpp` (the caps), `PLANS.md`.
- **Paces:** `PaceModel.cpp`, held to all 66 rows of Daniels' Tables 5.1 to 5.3 in `DanielsTest`
  (within 4 s/km; races within 0.25%).
- **Zone alerts, easy steps "too fast" only, the rep judging, the held R2:** TP3, NOTES.
- **Streak and X Run:** `act_training.json` and `training_vo2_*.json` (NOTES "TP4"); passed the
  family check on 16 November 2026.
- **The plan's memory** (missed sessions, the long-run offer, repeated weeks, moves, skip, pause, recalibration):
  `PlanRules`, its host tests and the 19 `plan_sim` scenarios Jon agreed on 17 November (NOTES "TP5"); the
  screens in the simulator.
- **Treadmill sessions:** `PlanBuilder`'s belt speeds (host-tested for every session and level); in the simulator
  a 5 x 400 m session took 95 s and 400.0 m a rep and 164 s and 400.0 m a jog, ten laps in all, and the `.fit` is a
  treadmill file with no positions and the entered distance (NOTES "Treadmill sessions").

**Not claimed:** that the cadence-derived speed matches your belt (it is an estimate until you enter the console's
distance, and learns from runs of 2 km or more), or that a treadmill time trial or race updates your paces (it does
not). **Not yet seen on a watch** at the time of writing (Jon tests 17 November): the plan's memory and the treadmill;
change the text above if the watch says otherwise. The glance is its own listing (below), built in TP6.

### X Training Glance (TP6: built, not yet on the store)

Its own listing, created after the app's (one listing installs one `.uapp`). Name **X Training Glance**; the
ID is the development `C4B5BAD6DC827E16` until Jon creates the listing and sends the portal's; then it goes in
the glance's `CMakeLists.txt` and `Resources/Glance/app-manifest.json`, and the CI step gains `$EXPECT`.

**Short description:** Today's X Training session on the glances screen. Needs the X Training app.

**Longer description:**

> - Today's session at a glance: what it is, its target pace, and when it is done, what comes next.
> - Your week as seven pips (done, today, still to come, rest, missed) and a bar of how far through
>   your plan you are.
> - Says when your plan is paused, has not started, or is complete, and when to open the app.
>
> **Needs the X Training app**, which keeps your plan; the glance shows what the app has saved.
>
> Made by HybridX.

**Facts checked against the code:** `Libs/Glance` and its host tests (every kind and state fits the band by the
faces' real widths); `TodayFile`, which the app writes and the glance reads. The previews come from the layout
code (`glance_preview.py --store`). **Not yet seen on a watch.**

### Hybrid Clock (a new listing, 4 December 2026)

The watch face (`x-clock/`), a **clockface** listing: one `.uapp`, no phone settings, no glance. **App ID:** `31E3682E63589904` (the portal's,
Jon, 4 December 2026; in the CMake file, the manifest and the simulator; the development ID was `F065DA9CE845FB7A`). **Tag:** `clock-v1.0.0`.
**Package:** `HybridClock-<v>.zip` (`clock-store-zip`), made by `x-clock/Utilities/pack-store-zip.sh`. **Images:** `x-clock/docs/store/`, in the
**Pulse** colourway (the face has no family card: it is not one of the seven apps). **The paste-ready text, the previews' order and Jon's steps (the
tag, the USB check, the upload):** `x-clock/docs/store/LISTING.md` (keep the two in step). Worn as development builds 0.1.0, 0.1.1 and 0.1.3, 2 to 5
December 2026 (his logs show no 0.1.2 or 0.1.4: the words WORK IS DONE and WEEK COMPLETE are first on the wrist in 1.0.0).

**Short description:** A HybridX watch face: your training week round the rim, today's X Training session and your form. Best with X Streak,
X Training and X Run.

**Longer description:** in `x-clock/docs/store/LISTING.md` (the week as the rim, the X for a colon, one word for what matters, the form band and
VO2max, raise to light, night, 12 or 24 hour, and that it is best with the X family).

**Facts checked against the code:**
- **The words, their triggers and their order:** `Core/Sources/FaceMood.cpp` (`decideMood`), the 157 host tests of the face, and `sim_face.sh`
  (the real service on pretend watches in the real file formats: TEMPO, DONE, REST UP, WORK IS DONE, ENGINE, n DAYS OUT, WEEK COMPLETE, FRESH
  LEGS, FIRST X, the status, STILL ON, and the night silent).
- **The rim's three levels:** `ActivityScore.cpp` and `WeekGrades.cpp` (a session scores the larger of its heart-rate load and 1.5 a minute for
  X Workout's kinds; "high" is 3.0 and "low" 0.25 times X Streak's fitness figure), with their tests.
- **The X for a counted session:** Streak's own test (its minimum minutes and kind), `FaceBuilder.cpp`.
- **The form band and WORK IS DONE:** Streak's thresholds (`LoadMath::wordFor`), `FormBand.cpp`; **VO2max and its trend:** X Run's `vo2max.json`
  through its own reader (`FamilyReader.cpp`).
- **Raise to light:** `LightPolicy.hpp` (3 s, not 22:00 to 06:00, not on the charger, 10 s apart); the kernel honoured it on Jon's watch (Gate F0b,
  x-clock NOTES), and he wore the face from 2 December.
- **The time stays right:** the GUI's own clock (`FaceClock.hpp`, `ViewAge.hpp`) and their tests; Jon's wear of 0.1.0, 0.1.1 and 0.1.3 (77 hours of logs, 2 to 5 December).
- **What it reads and writes:** the six apps' `act_*.json`, `streak_now.json`, `training_today.json` and `vo2max.json` by fixed name (it never lists
  the folder), and only its own `history.txt`, `face.txt` and `Logs/` (`Service.cpp`); nothing leaves the watch.
- **Text fits the round face:** `docs/experiments/audit.sh` (24 checks, pixel by pixel with the real fonts); every capture is on the panel's grid.
- **The package:** built locally as the tag will build it (`-DBUILD_VERSION=1.0.0`, a compile check) and run through the packager with
  `--expect-version 1.0.0` on 4 December: both SDK validators and the portal's manifest rules pass, the ID matches in every place, and it
  refuses a wrong version, a mismatched ID and a manifest without the activity keys.

**Not claimed:** battery life (no figure over days), UNA's built-in apps' sessions, Strava or the UNA app, phone settings (there are none), Body
Battery or anything medical, a working face without the X apps beyond a clock, and the 12 hour layout beyond "follows your settings".
**Not yet seen on a watch:** the face over several days' battery, the 12 hour layout, and the first-load boxes (two causes, both fixed in 0.1.1, neither
confirmed). The store build is `HybridClock_1.0.0.uapp` from the tag; Jon checks that exact binary by USB once before the upload.

### HybridX Race 1.1.0 (the update)

**What's new** (the listing's release notes, if the portal asks):

> HybridX Race joins the X family. Each saved race now counts in **X Streak**. The Saved
> screen shows your week and your streak, and the race's training load ("Load 39"), which
> X Streak turns into fitness, fatigue and form.

Race's description stays as it is on the store (`hybridx-race/docs/SUBMISSION.md`). One line
can be added to it: "Counts in X Streak."

## The X Training update (16 November 2026)

X Training (the sixth link slot) changes five listings that are already tagged at 1.0.0. Each
CHANGELOG has its new entry, dated 16 November; the packagers stamp the version from the tag.

| Listing | New version | Tag | What changes for the runner |
|---|---|---|---|
| X Streak (and its glance) | 1.1.0 | `streak-v1.1.0` | Counts X Training's runs; names each app as on the watch |
| X Run (and the VO2max glance) | 1.1.0 | `run-v1.1.0` | Reads X Training's minutes for its VO2max; `vo2.json` becomes version 5 |
| X Trail | 1.0.1 | `trail-v1.0.1` | Its Streak line counts X Training's runs |
| X Workout | 1.0.1 | `workout-v1.0.1` | The same |
| X Ride | 1.0.1 | `ride-v1.0.1` | The same |
| HybridX Race | not needed | | The same, and it has no CHANGELOG; tag `v1.1.1` and `apps-v1.1.1` only if you want it |

- **Order:** Streak and Run first. A Streak at 1.0.0 never counts X Training, and X Run 1.0.0
  never reads its minutes. Trail, Workout and Ride can follow, or wait for their next change.
- **Do not go back** to X Run 1.0.0 once 1.1.0 is on a watch: it cannot read `vo2.json` version 5.
- **Each tag** makes CI build that app's store zip (`*-store-zip` artifact); upload those, not
  local builds (steps 4 to 7 above).
- **X Training is not in this release.** It has no portal listing yet: it needs its portal App
  ID (it still has the development one, `6E050D707D4D2D32`), a packager, store previews and
  images, and its test on a watch. That is for its TP5 to TP7.

### What's new, for each update (paste into the portal's release notes, 16 November 2026)

**X Streak 1.1.0** (and X Streak Glance 1.1.0, unchanged):
> Counts X Training's runs, so a session from your training plan counts towards your week like any
> other. This week's list now shows each app by its name on the watch (X Run, X Trail, X Ride,
> X Workout, X Training).

**X Run 1.1.0** (and VO2max Glance 1.1.0, unchanged):
> Your X Training runs now count towards your VO2max, as X Trail's do: X Run reads them when it
> opens. Note: X Run's history file moves to a new version, so once this is installed do not go
> back to 1.0.0.

**X Trail 1.0.1**, **X Workout 1.0.1**, **X Ride 1.0.1**:
> The Streak line after a save now also counts X Training's runs.

**X Workout 1.0.1** adds:
> EMOM and AMRAP minutes can be any whole minute from 1 to 60: on that settings screen, L2 adds a
> minute and L1 takes one off (R1 still steps the usual lengths).

### Checked on 16 November 2026, before the tags

All nine packages were built locally as their tags will build them (`-DBUILD_VERSION=...`) and
each packager passed with `--expect-version`: the portal form, both SDK validators and the
App ID matching in every place (X Streak 1.1.0 and its glance, X Run 1.1.0 and its glance, X Trail,
X Workout and X Ride 1.0.1, and X Training 1.0.0). As on 9 November, those local zips are compile
checks only; the zips CI builds from the tags are the ones that go to the portal.

**Tag commands** (on the branch's head after the check below, or on `main` after the merge):
`streak-v1.1.0`, `run-v1.1.0`, then `trail-v1.0.1`, `workout-v1.0.1`, `ride-v1.0.1`, and
`training-v1.0.0` once TP5's gate has passed.

**X Training 1.1.0 (17 November 2026).** 1.0.0 was published from the tag `training-v1.0.0`, which is the
merge of PR #62 on the morning of 16 November: TP4 and before, so without the plan's memory (TP5), the
glance's file (TP6), the treadmill sessions, and the release set-up (the portal's App ID, the packager).
`training-v1.1.0` is tagged on the branch's newest commit, which has all of those. Jon agreed TP5's plan and
rules on 17 November. Its "what's new" for the portal:

> **What's new in 1.1.0**
> - **The plan learns from what you do.** A session you miss is noted; a missed key session takes a later
>   quality session's place, a week you mostly missed is repeated, and a missed long run is offered the next
>   day. A new **Changes** item on the main menu moves tomorrow's session to today (or today's to tomorrow),
>   skips a session, pauses the plan, or ends it.
> - **Time trials and races update your paces.** After a 5K time trial or a race the watch works out the 5K it
>   means: faster times update your paces from your next run; slower ones, or a big jump, ask you first.
> - **Treadmill sessions.** With the Treadmill switch on, today's session runs on the treadmill as UNA's
>   treadmill mode does: no GPS, speed and distance from your cadence, and the console's distance asked for
>   after you save. Where a step has a set speed the watch assumes the belt is at it, so a rep ends after the
>   time its distance takes; targets show as belt speeds (km/h or mph).
> - Getting ready for a glance that shows today's session (a separate listing, to follow).

The X Training long description (above, "1.1.0 text") now includes the plan's memory and the treadmill sessions. It
was written on 17 November before Jon's watch test: check it against what the watch does, and the store images
(`hybridx-training/docs/store/`, nine previews in `Resources/previews/`) were made on the same day.

## The Streak 1.2.0 update (23 November 2026)

Jon asked for the release on 23 November. X Streak and its glance carry Streak NOTES "S7" to "S10":
the family dashboard (By sport, Your numbers), the training load graphs, the Form page and "Opens
on", and the training load window that lets the X apps show form after a save. The CHANGELOG has
its 1.2.0 entry; one tag builds both packages at 1.2.0.

| Listing | New version | Tag | What changes for the athlete |
|---|---|---|---|
| X Streak | 1.2.0 | `streak-v1.2.0` | By sport, Your numbers, the graphs, the Form page, Opens on, the form toast |
| X Streak Glance | 1.2.0 | the same | Banked weeks show your form ("Banked. Form +14") |

**The other apps need no update for this.** Their versions on the store read the new
`streak_now.json` as before and ignore its two new keys: each released app's decoder (`run-v1.1.0`,
`race-v1.1.0`, `trail-v1.0.1`, `workout-v1.0.2`, `ride-v1.0.1` and `training-v1.2.0` all carry the same
`StreakNow.cpp`) was built from its tag and fed the new encoder's files, a typical one and the widest
(628 bytes, inside their 1,024-byte buffer); each gave the same Streak line as today's code. The
released glance (`streak-v1.1.1`) reads the new app's state the same way: its codec, built from the
tag, decoded a year-long state with the graphs' history (3,233 bytes; the worst case is 3,819, inside
its 6,144). Either listing can be updated first.

**Form on the apps' Saved screens** (S10) comes with each app's next update. Not tagged: the
versions would be X Run 1.2.0, HybridX Race 1.2.0 (`v1.2.0` and `apps-v1.2.0`), X Trail 1.1.0,
X Workout 1.1.0, X Ride 1.1.0 and X Training 1.3.0; each CHANGELOG's "Unreleased" has the entry.

### What's new (paste into the portal's release notes)

**X Streak 1.2.0:**
> - **By sport:** this week's time, sessions and distance from every X app, kind by kind, beside
>   last week's.
> - **Your numbers:** today's session from X Training, your VO2max from X Run and your weight
>   trend from X Weigh-in, in one place.
> - **Training load graphs:** press R1 on Training load for your fitness and fatigue over 12
>   weeks, your form, and your daily load. They start with your last two weeks and fill in from
>   there.
> - **Form up front:** a second Home page with your form, fitness and fatigue (L1 or L2 from the
>   mountain), and a setting to open straight onto it. Training load is now first in the menu, and
>   after your new sessions Streak says where your form now stands.
> - On a banked week, Home names today's X Training session.
> - Ready for the X apps' next updates, which show your form on their Saved screens.

**X Streak Glance 1.2.0:**
> On a banked week the glance now shows your form ("Banked. Form +14").

### Checked on 23 November 2026, before the tag

- Both packages built locally as the tag will build them (`-DBUILD_VERSION=1.2.0`), and both
  packagers passed with `--expect-version 1.2.0`: the portal form, both SDK validators (six phone
  settings), and the App IDs `BF63291BD26E20AC` and `BC8BFA0808314DB6` in every place. The app's
  zip has nine previews (Home, a session found, This week, Training load, the shield, the Form
  page, By sport, Your numbers, the graph), the glance's four. As before, the local zips are compile checks only:
  upload the ones CI builds from the tag (artifact `streak-store-zip`).
- Streak's 214 host tests, `hybridx-link`'s 58, and the family check (46 of 46).

**Tag:** `streak-v1.2.0`, on the branch's head after the merge of PR #75 (S10) into `main`.

## The December 2026 release (11 December 2026)

Jon asked for the store builds on 11 December, once Energy's five words and the face's faster start were in. Eight
listings change. Each CHANGELOG has its section dated 11 December (Race has none: its notes are below). Each tag builds
that app's `*-store-zip` in CI, and the packager refuses a binary whose version is not the tag's.

| Listing | New version | Tag | What changes |
|---|---|---|---|
| X Run | 1.2.0 | `run-v1.2.0` | Resume later; form on Saved; ready for X Energy |
| X Training | 1.3.0 | `training-v1.3.0` | target pace in the file; Treadmill or GPS confirm; form on Saved; ready for X Energy |
| HybridX Race | 1.2.0 | `apps-v1.2.0` (and `race-v1.2.0`, a label) | counts X Training in the Streak line; form on Saved; ready for X Energy |
| X Trail | 1.3.0 | `trail-v1.3.0` | ready for X Energy (form on Saved came in 1.1.0) |
| X Workout | 1.1.0 | `workout-v1.1.0` | form on Saved; ready for X Energy |
| X Ride | 1.1.0 | `ride-v1.1.0` | form on Saved; ready for X Energy |
| X Streak | 1.3.0 | `streak-v1.3.0` | Energy and readiness in Your numbers |
| Hybrid Clock | 1.0.1 | `clock-v1.0.1` | the time on the first frame |

- **Race's version comes from `apps-v*`** (the SDK's `una_app_setup_version`), and CI's Race packager checks that tag;
  `race-v1.2.0` only names the same commit, as `race-v1.1.0` did.
- **X Streak Glance does not change:** its code is the same as at `streak-v1.2.0`. The tag builds a glance zip at 1.3.0 too;
  leave it, and the glance stays 1.2.0 on the store.
- **Not in this release:** X Energy and its glance (their portal IDs are in, `A2D0E516924D45FE` and `136B65C77CA54C9A`;
  the rest is SL5: X Energy NOTES and `x-energy/docs/store/LISTING.md`), X Training Glance (still the development ID),
  X Weigh-in, Knitting and Trail Quest (no app change since their last tags), VO2max Glance (unchanged).
- **"Ready for X Energy":** each activity app saves Energy at the start and the end and this morning's readiness in its
  file (developer fields 20 to 22), read from X Energy's `energy_now.json`. Until X Energy is installed the fields are
  declared but hold FIT's invalid value. **Not yet seen:** what the UNA app shows for them then. X Run's outdoor runs have
  carried an invalid developer field since 1.0.0 (`distance_estimate`, set only on a treadmill), so one of Jon's outdoor
  X Run activities in the UNA app answers it: no "Distance estimate" card there means no empty Energy cards either. If it
  does show an empty card, do not upload: the fix (declare the fields only when X Energy's file is there, as X Training's
  `target_pace` is) would come as patch versions.
- **The order:** any. Each app reads and writes the shared files as before (the link's format is unchanged since
  16 November; `energy_now.json` is new and optional). Streak 1.3.0's Energy rows say "Needs X Energy" until it is installed.
- **Untried on a watch** (Jon chose to ship them as merged, 11 December): X Run's Resume later, and X Training's
  `target_pace` card in the UNA app. Both are simulator-checked (X Run NOTES "Resume later"; X Training NOTES "Target pace in
  the FIT file").

### What's new (paste into the portal's release notes)

**X Run 1.2.0:**
> - **Resume later:** stopping for a coffee? Pause, choose Resume later and leave the app. Next time X Run opens it asks
>   whether to carry on, and the run comes back paused where you left it. It is saved as one run when you finish.
> - **Your form after a save:** with X Streak installed, the Saved screen says where your form now stands ("Form now -18,
>   building").
> - Ready for X Energy (coming to the store): your Energy at the start and end of each run, and this morning's
>   readiness, saved with the run.

**X Training 1.3.0:**
> - **Your target pace in the activity:** a session with pace targets saves each step's target with your run, beside the
>   pace you ran.
> - **Treadmill run or GPS run?** After Start, one screen says which it will be, so the Treadmill switch is never missed.
>   R1 goes on, R2 goes back.
> - **Your form after a save:** with X Streak installed, the Saved screen says where your form now stands.
> - Ready for X Energy (coming to the store): your Energy at the start and end of each session, and this morning's
>   readiness, saved with the run.

**HybridX Race 1.2.0:**
> - **Your form after a save:** with X Streak installed, the Saved screen says where your form now stands, under the
>   race's training load.
> - The Streak line also counts your X Training runs.
> - Ready for X Energy (coming to the store): your Energy at the start and end of the race, and this morning's readiness,
>   saved with it.

**X Trail 1.3.0:**
> Ready for X Energy (coming to the store): your Energy at the start and end of each run, and this morning's readiness,
> saved with the run.

**X Workout 1.1.0**, **X Ride 1.1.0:**
> - **Your form after a save:** with X Streak installed, the Saved screen says where your form now stands, under the
>   session's training load.
> - Ready for X Energy (coming to the store): your Energy at the start and end of each session, and this morning's
>   readiness, saved with it.

**X Streak 1.3.0:**
> Your numbers has two new rows for X Energy (coming to the store): your Energy now, with its level (drained, low,
> balanced, energised or fully charged), and this morning's readiness.

**Hybrid Clock 1.0.1:**
> The face starts faster: the time is there the moment the face appears.

### The long descriptions

- **X Run** gains one line (after Treadmill mode): "**Resume later:** pause for a coffee, leave the app, and carry on
  where you left off next time." Added to its text above.
- The others stand as they are. X Energy's rows and fields are not claimed until X Energy is on the store.

### Checked on 11 December 2026, before the tags

- **All 16 host suites** pass as CI runs them (Race, Streak, Intervals' two, the link, Trail, Run, Weigh-in, Trail Quest,
  Knitting, X Sauna, Ride, Workout, X Training, X Energy, Hybrid Clock), and the five copy checks.
- **The family check, 56 of 56:** X Training, Run, Race, Trail, Workout three times and Ride save into one shared folder; each
  Streak line, each app's form after its save and Streak's fitness, fatigue and form match their references; each `.fit`
  carries the pretend X Energy's Energy at start and end and readiness 63; Streak counts all eight once, as their own kinds,
  and reads Energy 71 and readiness 63. The first run of it failed from X Run on: Resume later's new menu row (from main)
  had moved Save & End one press down, and the script held R1 on Summary. The script, and X Run's `sim_run.sh`, now press
  past it (X Run NOTES "Resume later").
- **X Training** with its new Treadmill or GPS screen: `sim_plan.sh` (13 laps, every record's target pace its step's, the
  link entry), `TREADMILL=1 sim_plan.sh` (belt x time on every designated lap, no positions, 810 m in the link) and
  `sim_treadmill_free.sh` (the entered 190 m in the file and the link).
- **X Run** `sim_run.sh 30` (saved, the link entry) and `DISCARD=1` (no `.fit`).
- **Hybrid Clock 1.0.1:** `load_check.sh` (the GUI's own clock about 100 ms before the service's; one family read on a cold
  start), `sim_face.sh` (full, banked, rest, empty, night), `capture_face.sh`, `audit.sh`; built for the watch at
  `-DBUILD_VERSION=1.0.1` and its packager passed with `--expect-version 1.0.1` (App ID `31E3682E63589904` in every place).
  As before, that local zip is a compile check only.
- **CI** green on `5e39c63` (watch builds, every store package as a dry run, host tests).

### The tags (Jon's: this session may not push tags)

On GitHub: the repository, **Releases**, **Draft a new release**. For each tag below: **Choose a tag**, type it, **Create
new tag on publish**; **Target** the branch `claude/trusting-knuth-wwpbda` at its newest commit; the title as given;
**Publish release**. Each tag starts its own *Watch builds* run (the **Actions** tab, about ten minutes), and that run's
`*-store-zip` artifact is the zip to upload.

| Tag | Title | Artifact |
|---|---|---|
| `run-v1.2.0` | X Run 1.2.0 | `run-store-zip` (`HybridXRun-1.2.0.zip`; ignore its glance zip, the VO2max Glance is unchanged) |
| `training-v1.3.0` | X Training 1.3.0 | `training-store-zip` |
| `apps-v1.2.0` | HybridX Race 1.2.0 | `race-store-zip` |
| `race-v1.2.0` | (optional, a label on the same commit, as `race-v1.1.0`) | none |
| `trail-v1.3.0` | X Trail 1.3.0 | `trail-store-zip` |
| `workout-v1.1.0` | X Workout 1.1.0 | `workout-store-zip` |
| `ride-v1.1.0` | X Ride 1.1.0 | `ride-store-zip` |
| `streak-v1.3.0` | X Streak 1.3.0 | `streak-store-zip` (`HybridXStreak-1.3.0.zip` only; leave the glance's) |
| `clock-v1.0.1` | Hybrid Clock 1.0.1 | `clock-store-zip` |

**Before uploading:** the UNA app check above (an outdoor X Run activity: is there an empty "Distance estimate" card?), and
the usual USB check of each tag's own `.uapp` (release-day step 5). The release notes are "What's new" above.

## X Energy 1.0.0 (two new listings; prepared 11 December 2026, SL5)

X Energy (`x-energy/`) and its glance, each its own listing, both released by one tag. The listing's text, what goes in each
zip, the previews' order and Jon's steps: `x-energy/docs/store/LISTING.md`. The changes: `x-energy/CHANGELOG.md`.

| Listing | Zip (CI artifact) | Tag | App ID |
|---|---|---|---|
| X Energy (new, a utility that starts with the watch) | `XEnergy-<v>.zip` (`energy-store-zip`) | `energy-v1.0.0` | the portal's `A2D0E516924D45FE` (Jon, 11 December 2026) |
| X Energy Glance (new, needs X Energy) | `XEnergyGlance-<v>.zip` (`energy-glance-store-zip`) | the same tag | the portal's `136B65C77CA54C9A` (Jon, 11 December 2026) |

- **The brand:** the Charge colourway (lime `#A3E635` on night black, the app's sleep lavender second; Jon, 11 December 2026),
  a crescent moon with a bolt in its hollow. Not on the family card, as Hybrid Clock: a "Works with your X apps" card instead.
- **Before the tag:** Gate SL5, Jon's week with the final build beside the store's X apps (`x-energy/docs/WATCH_TEST.md`).
- **The order:** the app, then the glance (it needs the app).
- **The move to the store's install** on Jon's own watch: copy `Apps/XEnergy/Data` off, delete `Apps/XEnergy` (two copies would
  both start at boot and both write `energy_now.json`), install from the store, copy `Data` into `Apps/A2D0E516924D45FE/`.
- **Asked of UNA, not yet answered:** whether a full-time autostart service is acceptable in the store (X Energy NOTES,
  "Questions for UNA" 6). Worth asking before the upload: it is the one thing that could get the listing refused.

### Checked on 11 December 2026 (here)

- Both built for the watch at `-DBUILD_VERSION=1.0.0` (Trail Quest's local recipe; CI's build is the one to install).
- Both packagers pass with `--expect-version 1.0.0`: the App IDs agree in the CMake files, the manifests and the simulator; the
  manifests pass the SDK's validators and the portal's own rule (the nine activity keys, no `previews` key); appVersion and
  minKernelVersion (1.4.0) are stamped from the binary. A wrong version and an untagged `0.0.0-dev` build are refused as a
  release; an untagged build packages as a dry run.
- The store images pass the contrast check and the new edge check (`hybridx-link/Tools/Brand/README.md`); every other
  listing's icons, the clock's links card and the family banner came out byte-identical.
- Every claim in the listing, the store images and the CHANGELOG checked against the app and X Energy's wellness rules:
  never "Body Battery", no "stress", no sleep stages, nothing diagnosed, "a wellness app, not a medical device".

**Found while checking, not changed here:** the family card (`06-the-x-family.png`) of HybridX Race, X Run, X Ride, X Workout
and X Streak still shows six apps (made on 9 November, before X Training joined), and Streak's cards 03 and 04 show its
screens from before S9. `store_images.py` makes them afresh; they need uploading only at each listing's next update.

## X Ride 1.1.1 (13 December 2026)

A fix, alone: after an auto-pause, X Ride's times went to 99:59:59, the calories to 99999 and the lap average to 0.0 km/h
(Jon's ride, 12 December 2026). Each auto-resume added about 49.7 days of riding: the service read the clock, auto-pause
resumed the ride with a later reading, and the second's sample went in with the earlier one, so the unsigned difference
wrapped. It has been in every release since 1.0.0. The cause and the fix: `hybridx-ride/docs/NOTES.md` section 7; the
change: `hybridx-ride/CHANGELOG.md` 1.1.1. Only X Ride changes.

- **Ours, not the SDK's.** The SDK's Cycling example counts whole UTC seconds once a tick, and its pause and resume take no
  clock reading, so it cannot go back. We took its auto-pause detector and put it on our own millisecond model (X Sauna's,
  then X Workout's), which needs every call in time order. X Workout and X Sauna keep that model but are not exposed: their
  pause and resume come from the buttons, between ticks, and X Workout's plan end pauses with the tick's own reading.
- **Nothing else changes:** the link's format, the screens and their words, the settings and the previews are as in 1.1.0.
- **A ride saved with 1.1.0 or earlier after an auto-resume** stays wrong: its `.fit` (timer 0, average speed 0.0, calories
  65534), its `act_ride.json` entry (0 seconds, load 65535) and X Streak's training load, which took that load once (NOTES
  section 7). Jon's ride of 12 December, replayed through 1.1.1's model, comes out right: 1:39:28 moving at 16.6 km/h.

### What's new (paste into the portal's release notes)

**X Ride 1.1.1:**
> Fixed: after an auto-pause, riding off could send the ride's time to 99:59:59 and the calories to 99999. Time,
> calories, average speed and the training load sent to X Streak are right again.

### The store images

The family card (`hybridx-ride/docs/store/06-the-x-family.png`) is made afresh with X Training in it (it showed six apps,
from 9 November). The banner and the other four cards came out byte-identical, so only the family card needs uploading,
in place of the old one. The long description stands.

### Checked on 12 and 13 December 2026, before the tag

- **Host tests:** 114 pass (two new: the service's order of calls, across the clock wrap; both fail on 1.1.0's model with
  4294967295 ms and 668106 kcal).
- **`capture_screens.sh`:** an outdoor ride with an auto-pause and an auto-resume, a discarded ride and an indoor Intervals
  session through the real service; every file check passes, with a new one: each file's timer time is within its elapsed
  time (88 s of 96 s outdoors). **`fit_check.sh`:** the nine scenarios pass.
- **The package:** built for the watch at `-DBUILD_VERSION=1.1.1` (Trail Quest's local recipe; a compile check, never for
  a watch), and `pack-store-zip.sh --expect-version 1.1.1` passed: appVersion 1.1.1, App ID `58F141AE44428F51` in every
  place, minKernelVersion 1.4.0; `--expect-version 1.1.0` was refused.
- **The store images:** the contrast and edge check passes (70 text blocks).
- **CI** green on the fix (`13afc10`: watch builds, every store package as a dry run, host tests).
- **Not checked:** an auto-pause and auto-resume on a watch with the fix. That is the USB check below.

### The tag (Jon's: this session may not push tags)

On GitHub: the repository, **Releases**, **Draft a new release**. **Choose a tag**, type `ride-v1.1.1`, **Create new tag on
publish**; **Target** the branch `claude/optimistic-pasteur-h357yv` at its newest commit (or `main`, once that branch is merged
into it); the title **X Ride 1.1.1**; **Publish release**. Its *Watch builds* run (the **Actions** tab, about ten minutes)
leaves `ride-store-zip` (`HybridXRide-1.1.1.zip`, the zip to upload) and `watch-apps` (`HybridXRide_1.1.1.uapp`, for the
USB check).

**Tagged** (Jon, 13 December 2026): `ride-v1.1.1` on `main` at `b5ae3fc` (pull request #92, the fix alone; this section,
the CHANGELOG's date and the family card came after it, so the tagged CHANGELOG still says Unreleased, which no zip carries).
Its *Watch builds* run passed, the X Ride store package step included (`--expect-version 1.1.1`, from the tag).

**Before uploading, the USB check** (release-day step 5): copy `HybridXRide_1.1.1.uapp` into `Apps/HybridXRide/` on the
watch, as `FAMILY_WATCH_TEST.md` section 2 (delete an older `.uapp` there, keep the other files), and power-cycle. Ride
outdoors with Auto-pause on and stop two or three times (lights, a junction). After each ride-off the time should carry on
from where it was, the zones should add up to about the ride's time, and the calories should be in the hundreds. Save it,
and open X Streak: the ride counts, with a load of a few hundred at most.

**Then the upload** (release-day step 6): X Ride's **Version** tab, **Upload New**, the zip itself, **Release**, **Confirm
and Publish**, with the release notes above; and the new family card in the listing's images. Before installing the update
from the store, delete the USB copy's `.uapp` (release-day step 7).

## Hybrid Clock 1.1.0 and X Energy 1.0.1 (prepared 21 December 2026)

F5, Energy on the face (`x-clock/docs/NOTES.md` "F5"; pull request #95, merged at `9397c2a`). Jon wore it with X Energy
and said "the clock and energy updates are working well" (21 December 2026), which is Gate F5. Two listings update; the
paste-ready text and Jon's steps are in each app's `docs/store/LISTING.md`.

- **Hybrid Clock 1.1.0:** with X Energy, a gauge at six o'clock filled and coloured by Energy; each morning until 11:00
  (or three hours after waking, never after 14:00) the bottom row shows readiness, time asleep and the shortfall against
  the sleep need; TIME FOR REST when Energy is drained. Without X Energy the face is as 1.0.1.
- **X Energy 1.0.1:** writes the sleep need (`"need"`, minutes) into `energy_now.json` for the face's shortfall. Its own
  screens do not change. The glance's code is unchanged; the same tag rebuilds its package with the corrected long
  description ("Until noon"), and its upload is optional.
- **Order:** X Energy 1.0.1 before, or on the same day as, Hybrid Clock 1.1.0. With X Energy 1.0.0 the face's morning row
  simply has no shortfall: nothing breaks.

**Not released, and why.** Since their last tags (`3138dd4`, and Ride's `b5ae3fc`), X Run, X Training, X Trail, X Workout,
X Ride, X Streak and HybridX Race changed only in their copy of the link library (`EnergyNow`'s new optional field, which
none of them reads) and in being built on SDK 1.8.0. Nothing a wearer sees changes, so they wait for their next real
change. X Weigh-in, Knitting and Trail Quest have not changed at all.

### What's new (paste into the portal's release notes)

**Hybrid Clock 1.1.0:**
> Your Energy on the face, with X Energy.
> - A gauge at six o'clock, filled and coloured by your Energy.
> - Each morning until 11:00: readiness, how long you slept and your shortfall against your sleep need.
> - TIME FOR REST when your Energy is drained.
> Without X Energy the face is as before.

**X Energy 1.0.1:**
> Your sleep need now reaches Hybrid Clock, so the face can show last night's shortfall each morning.

**X Energy Glance 1.0.1** (optional): `Wording only.`

### The store images and previews

- **Hybrid Clock:** two new previews in the zip, `8-energy` (a morning: TEMPO, the gauge nearly full, "74  6h32  -1h28")
  and `9-rest` (TIME FOR REST, "Energy 14, drained"), from demo states 10 and 11 (`store_previews.sh` now takes nine; the
  seven older ones came out byte-identical). One new listing card, `x-clock/docs/store/08-your-energy-on-the-face.png`
  (YOUR ENERGY ON THE FACE); the banner and cards `02` to `07` are unchanged. The long description gains one bullet (in
  LISTING.md); the short description stands.
- **X Energy and its glance:** no image or screenshot changes.

### Checked on 21 December 2026, before the tag

- **CI** green on `main` at `9397c2a` (watch builds with every store package as a dry run, host tests).
- **The packages:** built for the watch at `-DBUILD_VERSION=1.1.0` (Hybrid Clock) and `1.0.1` (X Energy and its glance)
  with Trail Quest's local recipe (a compile check, never for a watch). `pack-store-zip.sh --expect-version` passed for
  all three: appVersion 1.1.0 and 1.0.1, the App IDs `31E3682E63589904`, `A2D0E516924D45FE` and `136B65C77CA54C9A` in
  every place, the clock's nine previews in its zip. A wrong version (`1.0.1` for the clock, `1.0.0` for X Energy) was
  refused.
- **The store card:** the contrast and edge check passes (108 text blocks on the clock's listing).
- **Not checked:** the store-built binaries on a watch. They are the code Jon has worn since F5, rebuilt at the tag; X
  Energy's file is checked once after the store update (its LISTING.md, step 3), the face by the USB check below.

### The tags (Jon's: this session may not push tags)

Once this section's pull request is merged, on GitHub: **Releases**, **Draft a new release**, **Choose a tag**, type the
tag, **Create new tag on publish**, **Target** `main` at its newest commit, the title, **Publish release**. Two releases:

1. `energy-v1.0.1`, "X Energy 1.0.1": its *Watch builds* run leaves `energy-store-zip` (`XEnergy-1.0.1.zip`) and
   `energy-glance-store-zip` (`XEnergyGlance-1.0.1.zip`).
2. `clock-v1.1.0`, "Hybrid Clock 1.1.0": `clock-store-zip` (`HybridClock-1.1.0.zip`) and `watch-apps`
   (`HybridClock_1.1.0.uapp`).

**The USB check** (the face only, once): in `Apps/HybridClock` on the watch delete the old `HybridClock_*.uapp` (keep
`history.txt`, `face.txt` and `Logs`), copy `HybridClock_1.1.0.uapp` in, power-cycle, choose the face. With X Energy the
gauge is at six o'clock; before 11:00 last night is in the bottom row. Then delete the USB copy before installing the
store's update. **Then the uploads:** X Energy first, then Hybrid Clock (each listing's **Version** tab, **Upload New**,
the zip itself, **Release**, **Confirm and Publish**, with the notes above), and the clock's new card `08` in its images.
