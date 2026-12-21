# Hybrid Clock (the watch face; code in `x-clock/`): notes

**The face is named Hybrid Clock (Jon, 2 December 2026) and is being built in the HybridX brand: see `DESIGN.md` for the
look and voice, and "Hybrid Clock: phases F1 and F2" below for what is built.** The rest of this file is the project's
history under its working name "X Clock", from the Clock Probe (F0 and F0b) that settled what a face can do.

A watch face for the UNA Watch that shows the HybridX family's data. **Phase F0 (the Clock Probe) has run on
Jon's watch for three days and its main questions are answered (below); the wrist's battery cost is not settled.
Phase F0b (version 0.2.0 of the probe, which asks the kernel for the backlight on a raise) ran on Jon's watch:
a face can light the screen on a raise by asking ("Gate F0b: first results")**; no face has been designed or built yet. Read this at the start of each X Clock
phase, and work only on that phase.

- Probe steps for Jon: `PROBE.md`.
- The concept, shown to Jon on 26 November 2026 (a private page, 64-colour mock-up with ten states and the
  rule list): https://claude.ai/artifact/UyshHJqNEqoQuHCBsqEqjf. It is a concept, not a decision.

## Hybrid Clock: phases F1 and F2 (from 2 December 2026)

Jon's decisions: **name Hybrid Clock**; the activity-level rule and the colours as proposed; **the HybridX brand, with Space
Grotesk for headers**. The plan (approved 2 December): the face in the brand, a generated and committed asset pipeline,
the pure core with host tests, then the service and the GUI iterated on simulator captures, with the checks and a handover
for Jon's Gate F2 (he installs `HybridClock_0.1.0.uapp` and wears it).

**Step 1 done (scaffold and brand pipeline):**
- `Software/Libs/Core` (pure), `Libs/App` (service), `Apps/LVGL-GUI`, `Apps/HybridClock-CMake`; identity and App ID in `DESIGN.md`.
  Forked from the probe's headers (one time, **not drift-checked**, since the probe is frozen): `CivilDate`, `Fixed`,
  `LightPolicy`, `LightLog`, `FrameWatch`, namespace `HybridClock`. Copied with drift checks (`check-copies.sh`,
  `hybridx-link/Utilities/check-link-copies.sh`, both now cover the face): the activity link, X Training's `TodayFile`, X Run's `GlanceView`.
- **Fonts and the X image generated and committed** by `assets/gen_assets.py`: Space Grotesk Bold 56 (the time) and Bold 20,
  Medium 16 and 14, Anton 32, the blade X at 28 px (37 wide). `fonttools` cuts Medium and Bold from the variable font
  (its default is Light); `lv_font_conv@1.5.3`, 2 bits, uncompressed. `pip` (fonttools, pypng, lz4, Pillow) and `npx` both work in the container.
- **The screen is drawn** (`FaceScreen`) from `FaceView` (the data contract, header-only) and rendered by
  `docs/experiments/capture_face.sh` over eight demo states (`Demo.hpp`). First look at the captures: the brand type and the
  width, brightness and length coding of the rim read clearly; the time had to shrink from 64 to 56 px to clear the date
  and the ring, and the VO2 trend moved beside its figure to clear the rim.
- The icon: a `clock` colourway in the brand module (graphite disc, yellow seven-segment ring, white blade X), written to `x-clock/Resources/`.
- The watch build links (local compile check): **`HybridClock_0.1.0.uapp` 193 KB** (the probe's was 206 KB; GUI 185 KB with the
  fonts, service 3.6 KB for now). CI builds and collects it as `hybrid-clock`; `ctest` runs both host-test binaries
  (probe 103 tests, face 21 so far).

**Step 2 done (F1, the pure core; 3 December 2026, 122 face tests, probe's 103 unchanged):**
- `Core/Header` + `Sources` (namespace `HybridClock`, the GUI-used ones header-only): `FaceConfig` (`face.txt`), `ActivityScore`
  (the agreed rule: `max(HR load, minutes x floor)`, floor 1.5 a minute for X Workout's three kinds; thresholds from Streak's
  fitness; `gradeDay`), `DayHistory` (14 days of the watch's own active minutes, saved as text; **a new day's first active-minutes
  reading that still equals yesterday's final one is ignored until it changes**, which is what Jon's `days.csv` shows the sensor
  doing just after midnight), `FaceClock` (the GUI's own clock: reading + kernel tick, rolls the day, wrap-safe), `FaceText`
  (date, time, VO2 text), `FormBand` (Streak's four zones; marker 0..100, 20 points of form-over-fitness a zone), `WeekGrades`
  (the rim: level, fill, movement, planned), `FaceMood` (the twelve rules, in order), `FaceBuilder` (the service's one call:
  `buildFace(FaceInputs)`, plus `vo2RunUtc`/`ageSeconds`).
- **`StreakProjector::loadFigures()`** is new in the link's original (and the nine synced copies): Streak's fitness and fatigue
  moved to today even while the form word is still Learning. Additive; the link's 60 and Streak's 214 host tests pass.
- Decisions made while building, **for Jon to hear**:
  1. **`low` is 0.25 x fitness, not the 0.65 x floated.** At Jon's fitness of about 46 that is 11 points, not 30, so a 20-minute easy
     jog shows a (short) bar instead of a day off. `face.txt` takes `low = 0.65` to restore it.
  2. **The face lights on every raise by default** (`light = on`); the probe alternated days only to measure the battery.
  3. **"A session counted today" (the X colon, BANKED) is Streak's own test**: at least Streak's minimum minutes and, if the goal is
     one kind, that kind (`streak_now.json`'s `min`, `sc`). A 5-minute walk does not light the X.
  4. **ENGINE +x.x uses X Run's `utc` (its latest run's end), not the file's modification time**: opening X Run rewrites the file,
     which would have kept the headline alive for a day after every open. A tiny scan (`vo2RunUtc`) reads it; X Run's reader is untouched.
  5. **No headline for a miss, and none for an unreachable week**: "n TO GO" fires only when the sessions left can still be done
     and need all but at most one of the days left.

**Step 3 done (F2, the live face; 3 December 2026; 153 face tests, the probe's 103 unchanged):**
- **The service** (`Libs/App`) reads the family's files with `FamilyReader` at start, on each GUI resume (20 s apart at most), every
  ten minutes and at midnight; keeps `history.txt` (saved hourly, at midnight and on stop, via a new copy swapped in); lights the
  screen on a raise (`LightPolicy`, 3 s, not in the quiet hours, not while charging, not within 10 s, never while another app is in
  front) and tells the GUI to play the flourish; sends the local time once a minute and the view whenever it changes. It subscribes to
  nothing the face does not draw: the battery, the charger, the day's steps and active minutes, the wrist. `Logs/face_events.csv`
  (utc, seconds, event, detail; moved aside past 96 KB) records starts and stops with reasons, the GUI's resumes and suspends, each
  read, each light decision (150 a day), and **the voice whenever it changes**, so the wear week shows what the face said and when.
- **The GUI** (`Model`, `FaceScreen`) keeps its own clock (`FaceClock`: the service's last reading plus the kernel's tick; rolls the
  day), ages the view to it (`ViewAge`) and asks the service again if the day has moved on and it has gone quiet. **The wake flourish**
  draws the week's bars in, a day after another over about a second, when the service says a raise lit the screen.
- **Verified in the simulator on pretend watches** (`sim_face.sh`, the real service and the real formats; all eleven scenarios pass):
  the voice for each (TEMPO, BANKED 3 of 4, REST UP with the next session named, EASE OFF, ENGINE +1.0, 3 DAYS OUT, WEEK CLOSED,
  FRESH LEGS, FIRST X for a watch with nothing or with files that do not read), STILL ON at 19:50, silence and no light at 22:55,
  `light = off`, the first raise asking the kernel for 3000 ms and the next two debounced, and the flourish playing (seven frames
  taken after a raise show the bars growing). A bad file reads as absent and never crashes it.
- **The audit changed the design** (`audit.sh`, DESIGN "What fits"): the first drawing's 56 px time reached the rim with the X between
  its digits, so the time is **52 px with two pixels less between its digits, the X 26 px tall**; the headline and line boxes were
  narrowed to stay inside the disc; plan lines longer than 21 characters drop the pace (`planLine`); the word for easy-with-strides is
  "Strides". 12 hour time got a layout (AM/PM under the colon), the tightest on the face. Every demo capture is on the panel's grid.
- **The watch build links**: local ARM compile check, `HybridClock_0.1.0.uapp` **222 KB** (the probe's was 206 KB): service 31 KB of
  code and 18 KB of RAM, its deepest frame about 2 KB (`readFamily`) on a 10 KB stack; GUI 184 KB of code and 139 KB of RAM.
- **What only the watch can say**: how Space Grotesk reads at 14 to 16 px on the real panel; the colour cast; whether the lift lights
  and the flourish feels right; that the time stays right after X Training or X Workout; the battery over a few days.

**0.1.1 (2 December 2026, after Jon's first photos of 0.1.0 on his wrist; 157 face tests):** Jon: "generally looks good", but (1) the
face first loaded with rectangles for the numbers (reloading fixed it), and (2) it said EASE OFF on a day X Training's plan said a
threshold run: link the plan if X Training is installed, else another status from the data.
- **Voice reordered** (DESIGN "The voice"): a session due today in X Training (state Session) is rule 4, **above EASE OFF** (now 5),
  ENGINE, WEEK CLOSED and BANKED; EASE OFF still speaks with no plan, on a rest day or when the session is done. EASE OFF was Streak's
  own word (form below -30% of fitness: fatigue, the 7-day load average, well above fitness, the 42-day one), as the band's orange
  left zone shows; the contradiction was the order, not the number. **A status** (rule 13) is the fallback: "2 OF 4" with
  `formatFormLine` under it, or "n THIS WEEK", or "n SESSIONS" from the apps' own files; silent at night and with no date.
- **The first-load rectangles**, two causes, both fixed: the time font had no hyphen, so "--:--" (the state before any message from the
  service, and the selector's preview, which has no service) drew LVGL's missing-glyph boxes; and the service's startup grace (5 s, counted
  from before `start()`) could expire before a cold first load of the GUI, so the service left and the GUI never got data. Now: the font has
  the hyphen (the audit fails on any missing glyph); the grace is 20 s from the end of `start()`; the GUI asks the service for its data at
  once and every 2 s for the first minute, then every minute, until it has a time and a view. Not confirmed on the watch which it was: Jon's
  first-load `face_events.csv`, if kept, would show `stop,no GUI`.
- The two marks in his second photo (a tick at the upper right, a cross at the lower right) read as the face selector's own accept and
  cancel marks drawn over the running face; the SDK's port invalidates the whole screen on every resume, so they are not left in the framebuffer
  by the face. Not confirmed.
- **The log's `read` lines carry `fit=`, `fat=`, `form=` and the word's number**, to compare with Streak's Training load screen.

**0.1.2 (2 December 2026, evening; Jon: "working really well so far"):** two taste changes. The headline was too big and drew the eye from the
time: **Anton 24 instead of 32** (`HEAD_PX` in `gen_assets.py`, the font now `anton_head`), the time and X 3 px lower and the headline 6 px lower
(time to headline 13 px, headline to line 7), which also gave the time's top corners 2 px more room off the rim (the audit margins grew).
**The date is white** (silver at night; it was silver, and a night slate that was nearly black). No logic changed; 157 face tests, the audit
(24 checks) and the grid check pass; the watch build is `HybridClock_0.1.2.uapp`.

**0.1.3 (2 December 2026, late):** Jon does not like the word BANKED. The headline for "a session counted today" is **DONE** (`Mood::Done`, the
log's `view,done`); the rule, its place (8th) and its line ("n of 4 this week") are unchanged. The Streak glance's own "Banked. Form +14"
(`formatBankedForm`, the link library) is a different product's text and was left alone.

**F4, the first store release, 1.0.0 (4 December 2026; Jon: "publish this for first release now", with the portal's App ID `31E3682E63589904`):**
- **Prepared, not tagged.** The App ID is in the CMake file, the simulator and the new `Resources/app-manifest.json` (type `clockface`, the portal's nine
  activity keys "not used", no `previews` key, no config). The version now comes from `clock-v*` tags (`Software/cmake/clock-version.cmake`, as every other
  app): **untagged builds are `HybridClock_0.0.0-dev.uapp`**, no longer 0.1.x. The service logs the build's own version.
- **The package** is `x-clock/Utilities/pack-store-zip.sh` (X Training's, for one listing): built locally as `-DBUILD_VERSION=1.0.0` (a compile check) and run
  with `--expect-version 1.0.0`, it passed both SDK validators and the ID match, and it refused a wrong version, a mismatched ID and a manifest without
  the activity keys. CI has a `Hybrid Clock store package` step and the `clock-store-zip` artifact (a dry run until a `clock-v*` tag).
- **Previews and images**: seven previews from the demo states (a new demo 9, the status with no plan), and the gallery in the Pulse colourway (the clock's
  `accent2` is now the HybridX yellow, so the X shows on the light cards); no change to any other app's images or to the family banner.
- **The text and Jon's steps** are `docs/store/LISTING.md` and the "Hybrid Clock" section of `hybridx-link/docs/STORE_RELEASE.md`. Not claimed: battery life,
  UNA's built-in apps, anything medical. Not yet seen on a watch: days of battery, the 12 hour layout, the first-load boxes' cause.
- **Left to Jon**: the tag `clock-v1.0.0`, the USB check of that exact binary, the portal upload (Version tab, Upload New, the zip, Release).

**0.1.4 (2 December 2026, late):** Jon's wording: EASE OFF becomes **WORK IS DONE** with the line **"Focus on recovery"** (sentence case, as the
other lines; he wrote "Focus on Recovery"), and WEEK CLOSED becomes **WEEK COMPLETE**. Triggers, order and colours are unchanged; the log's rule
names (`ease_off`, `week_closed`) and `Mood::EaseOff`/`WeekClosed` stay, as the rules are still those; Streak's own word for the form zone is still
"ease off". Worth watching on the wrist: "WORK IS DONE" sits near "DONE" (a session counted), and shows all day, not only in the evening.

**Wear log, 2 to 5 December 2026 (Jon's `Logs/face_events.old` and `face_events.csv`, 77 hours, 1785 + 718 lines; read on 5 December):**
- **Which builds ran: 0.1.0, 0.1.1 and 0.1.3 (7 starts on 0.1.3, the last on 5 December 12:58). 0.1.2 and 0.1.4 never started on the watch.**
  So "WORK IS DONE / Focus on recovery" and "WEEK COMPLETE" have **not yet been on his wrist**: the log's heads are still EASE OFF and its line "Easy
  means easy.". Their first sight is the 1.0.0 USB check. (Earlier docs said he wore 0.1.4; corrected.)
- **Stability.** 24 service runs; 22 ended with `COMMAND_APP_STOP` (the kernel asking the app to stop: USB mode, or an X app taking the screen) and
  2 with no stop line (4 Dec 13:55 to 14:02 and 5 Dec 12:50 to 12:57, each within minutes of a USB connection and restarted by itself). No
  `stop,no GUI` line: the first-load cause (2), the service giving up, never happened. **Every X Training session stopped the service and it came
  back at the end**: tempo on 3 Dec (12:18 to 13:18) and the long run on 4 Dec (about 06:06 to 07:42, 95 minutes); each time the next read counted the
  session (`sessions` 35 to 36 to 37) and the numbers moved: fitness 69 to 74 to 78, fatigue 94 to 122 to 139.
- **The numbers decay as the model says**: at midnight 4 to 5 Dec fitness 78 to 76 (x 41/42) and fatigue 139 to 119 (x 6/7), form -61 to -43. To be
  compared by Jon with Streak's Training load screen on one of those days (not yet done).
- **The voice.** Every daytime view that was not the plan's word was **EASE OFF**, on all four days: Streak's word was `5` (Overreaching, the face's
  EaseOff zone) throughout, with fatigue 1.4 to 1.8 times fitness. So **the status (2 OF 4), DONE, WEEK COMPLETE, ENGINE and FRESH LEGS have never
  spoken on his wrist**, and after a session the plan's word is replaced by EASE OFF (rule 5 outranks rules 7 and 8). Not a bug: the order is the
  one Jon agreed, and the zone is Streak's own. But with a heavy block the face says one word for days; for the owner to decide, perhaps after the
  store install (a 1.0.1 could let DONE and WEEK COMPLETE speak for the hour after a session).
- **The light.** 369 requests sent, 0 failed (the kernel accepted every one): 84, 104, 127 and 54 (part day) a day, at 3 s each 4 to 6 minutes of
  backlight a day. Skipped: `quiet` 9, 58, 53 and 33 a day (the wrist moves in the night and the quiet hours held), `hidden` (another app in front)
  75, 62, 5 and 9, `debounce` 13 to 25.
- **The battery.** The log carries no battery reading except the three words: CHARGING at 91% (2 Dec 19:35), LOW BATTERY 7% (5 Dec 06:00) and
  CHARGING at 5% (5 Dec 10:05). That is about 84 points in 58 hours, **1.4 to 1.5 points an hour (about a third a day)**, with a tempo, a 95-minute
  long run and roughly 100 raises a day in it. The face's own share cannot be separated from those, so the listing still claims no figure. A
  `batt=` on the tick and light lines would let the next log say; not in 1.0.0.

**The store build's first log, 1.0.0 (Jon's `Logs/face_events.csv` from the store install, 5 December 12:57 to 18:08, 5 hours; read on 5 December):**
- **It is the tagged build and it works from the store's folder.** `start,v1.0.0` (the version stamp from the tag), its own `history.txt` (`days_kept`
  0 then 1), and the family's files read through `../SharedData` exactly as the development copy did: `acts=5/5 sessions=37 streak=ok plan=ok vo2=ok`
  and the same `fit=76 fat=119 form=-43 word=5`. No `stop,no GUI`; the first start drew a frame (`gui_resume frames=1`) and decided
  `head=WORK IS DONE line=Focus on recovery`, the first time those words were decided on a watch. Whether they fit the round face on the panel is
  for Jon's eyes (the audit says they do).
- **Both copies were installed**: the 0.1.3 and 1.0.0 services start and stop in turn at 12:57:48 to 12:58:05 (the watch face picker starting each
  face as it is scrolled past). The USB copy's `.uapp` should be removed, as LISTING.md step 5 says.
- **One service loss** with no stop line: last event 13:34:35, next start 13:57:30 (23 minutes), no new session counted; self-recovered. Cause unknown
  (the F0 pattern: "not one app").
- **Another app in front for about three hours**: no `gui_resume` between 15:08:57 and 18:07:55, 38 raises skipped as `hidden` (so the light rule "never
  while another app is in front" held on the watch), and the service kept ticking every 10 minutes throughout, so it survived whatever was in front
  (unknown which; no session was added to the count). The 25 lights sent (3 s each) were all accepted.
- **The log ends at 18:08:00**: CHARGING at 100% then `COMMAND_APP_STOP` (the charger or USB).

### Loading faster (1.0.1, 11 December 2026)

**Jon:** "the watch face sometimes takes half a second to load on the watch."

**Why.** The GUI had no clock of its own until the service's first `FACE_CLOCK`, so it drew "--:--" until then. On a cold
start the service did, before sending it:
- `start()`: the log folder, the log's rotation, `face.txt` and `history.txt`, the settings request (up to 100 ms), the
  sensors;
- the first minute: `onNewDay(first)` read the family's nine files;
- `saveHistoryNow()` wrote `history.txt` (the hour key had changed from none), straight after loading it;
- then, on `COMMAND_APP_NOTIF_GUI_RUN`, the settings again and **a second full read** of the nine files, and only then the
  clock.

On the watch each file costs an exists, an info, an open and a read, so two reads of nine files plus a write is the
likeliest part of the half second. "Sometimes" fits: a cold start only, when the kernel has stopped the face (another
app, USB); a resume keeps the GUI and its clock.

**The fixes:**
1. **The GUI reads the watch's clock itself**, as the SDK's own faces do (`ClockfacePeak`'s `Model::now()`: `time()` and
   `localtime_r()` in the GUI, at start and on resume). `LocalClock.hpp` (`clockFrom`, `readLocalClock`), header-only and
   host-tested, is shared by the service's `clockNow()` and the GUI's `Model::readOwnClock()`, called in the Model's
   constructor (before the screen is built, so the first frame has the time) and on every resume. The 12-hour setting and
   the date order are the kernel's, which only the service can ask: the GUI keeps the last the service sent, so on a cold
   start a 12-hour wearer sees 24-hour time until the service's first message (about 100 ms in the simulator).
2. **The service sends the time first.** On `GUI_RUN` the clock goes before the settings and the read (and again after only
   if the settings changed); on `GUI_REFRESH` the clock and the held view go first, the settings and (at most every 20 s)
   the read after, and the view again only if it changed.
3. **One read on a cold start.** The first `onNewDay` before the GUI runs no longer reads the files (the GUI's start does),
   and the first minute no longer saves the history it has just loaded.

**Checked (simulator):** `docs/experiments/load_check.sh [scenario]`. The GUI's log line `own clock: set` comes before the
service's first clock reaches it; the service's `the clock sent first` comes before its `read`; a cold start has exactly
one `read` (`gui run`), none at `new day`. `LocalClockTest` (the year's end, no local breakdown, an unset clock, and
`readLocalClock` against `clockFrom` of the same second); `sim_face.sh` (scenarios, at night too), `capture_face.sh`,
`audit.sh`. **Not verified:** the half second on the watch, which the simulator's fast files cannot show. Jon's test: the
face from the 1.0.1 store build, after an X app has run, and after a USB connection.

## F5: Energy on the face (from 21 December 2026; plan agreed with Jon)

**What Jon asked for** (20 and 21 December 2026), when X Energy is on the watch:
- an Energy gauge all day;
- on a morning, readiness, time asleep and the night's shortfall against the sleep need, in the VO2max row's
  place, then the VO2max again;
- readiness standing in for a sleep score until X Energy develops sleep further;
- the shortfall for last night only, not the week's debt;
- a headline when Energy is very low.

**The plan:** `/root/.claude/plans/` in the session; its points are below and in DESIGN.md once built.

- **The data:** X Energy's `energy_now.json` (the link's `EnergyNow.hpp`), read with the family every 10 minutes.
  - A missing file, or one older than 45 minutes (`energyFresh`), draws nothing Energy-related.
  - The sleep need is not in the file yet. X Energy will add an optional `"need"` (minutes); without it the
    shortfall is left out.
- **The gauge:** a short arc at six o'clock, not a ring.
  - The rim fills radii 100 to 118 and the text everything inside 98.
  - Centre-line radius 93, 4 px wide, 30 degrees either side of six o'clock.
  - It fills from the left in X Energy's five level colours (its `Theme.hpp`), and is dimmed at night.
  - Charging or off the wrist, it shows the track only.
- **The morning row:** `74  6h32  -1h28`.
  - Readiness is a bare number in its level's colour, then the night in silver.
  - With the words, `Ready 74  6h32  -1h28` is 151 px. Where the row sits, the disc leaves about 140 px (the
    audit: -3.2 px), so the words went.
  - Alternatives that fit: `Ready 74  -1h28` (108 px, without time asleep) and `Slept 6h32 -1h28` (116 px,
    without readiness).
- **The voice:** **TIME FOR REST**, not "Rest Up", which rule 9 already says on X Training's rest days.
  - It speaks when Energy is drained (under 20), with the line "Energy 14, drained".
  - It ranks after X Training's day and before WORK IS DONE.

### Gate F5a: the mock-up (21 December 2026)

Drawn from four new demo states (`Demo.hpp` 10 to 13) in the simulator, not yet from real data:
- 10: a Thursday morning with the plan's TEMPO;
- 11: a drained afternoon;
- 12: an evening, DONE;
- 13: a long night over the need.

The captures are `docs/screens/f5-demo10.png` to `f5-demo13.png`, and side by side in `f5-mockup.png`.

**Verified:**
- the audit passes, 29 checks:
  - the morning row's worst case, `000  10h00  +10h00`, is 136 px, +2.5 px inside the disc;
  - TIME FOR REST fits;
  - the gauge (radius 91 to 95) is clear of the movement hairline (100), and its ends (y 198.8) are clear of
    the VO2 row and the morning row;
- every capture's pixels are on the panel's grid (demos 0 to 13);
- the host tests pass (162 and 103).

**For Jon to judge:**
- the gauge's span and colours;
- the bare readiness number, or one of the alternatives;
- the words TIME FOR REST and "Energy 14, drained".

**Seen in the captures:** on Thursdays today's white mark and Thursday's bar sit right outside the gauge
(six o'clock is in Thursday's segment). The teal hairline separates them, but the bottom is busier that day.

Jon approved the mock-up as drawn (21 December 2026: "This is good to fit everything in").

### F5 built (21 December 2026)

- **X Energy's file gains `"need"`** (the link's `EnergyNow`, `needMin`, 180 to 720 minutes, optional; an older reader
  ignores it, a bad value is dropped alone). X Energy writes its setting (`mNeedMin`, 6 to 10 hours). Its
  `sim_run.sh` checks it.
- **The face's core:**
  - `FamilyReader` reads `energy_now.json` with the rest (one more file on the cold start's single read);
  - `buildFace` (`energyFrom`) takes it only while fresh (`energyFresh`, the watch's UTC against the file's): the gauge
    (`energy`, `energyShown`), how long it stays fresh (`energyUntil`), and the morning row;
  - the morning row needs last night to be the evening before today, the wearer awake, and the time between waking and
    `morningEnd` (11:00, `morning` in face.txt; or wake + 3 h; never after 14:00);
  - `FaceMood` rule 4a, TIME FOR REST: Energy shown and under 20 (Drained), not asleep, napping or awake in the night;
  - `ViewAge`: the GUI drops the gauge (and TIME FOR REST) when the file would have gone stale, and the morning row at its
    end, by its own clock, as it ages the headline when the service is dead;
  - `FaceView` is 100 bytes (two fields added: `morningUntil`, `energyUntil`).
- **The service** logs the file with the family read (`energy=68 need=480`, `(stale)`, `bad`, `none`), and an `energy`
  event when the gauge's level, its track-only state or the bottom row changes.

**Verified:**
- host tests: the link 74, X Energy 128 (the goldens unchanged), the face 175 (13 new: the reader, freshness, charging and
  off the wrist, the morning window's edges, a late wake, the shortfall's sign, a missing need or readiness, no night or a
  nap, the rule's threshold and its order against the plan and WORK IS DONE, silence at night, `ViewAge`, `morning` in
  face.txt) and the probe's 103;
- the copy checks (the link in 10 apps; the face's 18 files);
- `audit.sh` 29 of 29; `capture_face.sh`: demos 0 to 13 on the grid, and demos 10 to 13 identical, pixel for pixel, to
  the approved mock-up; `load_check.sh` passes (the family still read once on a start);
- `sim_face.sh` with four new pretend watches (`make_face_family` morning, drained, stale, charging), the real service
  reading X Energy's file as its own encoder writes it: the gauge at 84 with last night in the bottom row; TIME FOR REST at
  14; a two-hour-old file drawing nothing; charging drawing the track alone with no word; and `full` (no X Energy) drawing
  nothing of its own. Captures: `docs/screens/f5-live-*.png`;
- X Energy's `sim_run.sh`: 20 checks, `need` 480 in the file it writes;
- the watch's compiler: `HybridClock_0.0.0-dev.uapp` and `XEnergy_0.0.0-dev.uapp` build with no new warning.

**Not provable here (Gate F5, Jon's wrist with X Energy):** the gauge's colours on the panel; the morning row on a real
wake (it needs X Energy to have settled a night: `n` for the evening before); TIME FOR REST on a real drained day; that
the gauge follows Energy through the day (the face reads every 10 minutes, X Energy writes on a change and at least every
30).

## Phases

| Phase | Work | Status |
|---|---|---|
| F0 | The Clock Probe: what a Clockface-type app can do on the watch | **Done on Jon's watch (27 to 29 November): see "Gate F0: results".** Open: the wrist subscription's cost, the colours, and **whether a face can light the screen on a raise** (the probe never asked). |
| F0b | A small change to the probe: ask for the backlight on a wrist event, debounced, with quiet hours | **Done on Jon's watch (29 Nov to 2 Dec): a face can light the screen on a raise by asking** (Jon: "Lift to raise works well"; the kernel accepted all 98 requests; battery peaks agree). Open: the light-off-day control in his words, and how long it stays lit. See "Gate F0b: first results". |
| F1 | The pure core: the activity-level rule, the week's grades, the voice, the face's clock, host tests | **In progress** (3 Dec; step 2 of the plan) |
| F2 | The face: rim, time, X colon, headline, bottom band, night, the wake, the service; simulator captures; text-fit audit | **In progress**: the screen is drawn (step 1) |
| F3 | On Jon's wrist: a week of wear, the face's battery cost and stability | After F2 (Gate F2) |
| F4 | The store listing, a phone settings page | After F3 |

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
("Clock Probe" on the watch), `APP_TYPE Clockface`, version 0.1.0 (F0) and **0.2.0 (F0b)**, development APP_ID `D3D9144125A884DD`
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
| A raise lights the screen | **No** (Jon, 29 Nov: "doesn't work at all with this face"). **Expected, and not yet a finding about faces**: the probe never sends `RequestBacklightSet`. In the SDK's Running, Cycling and Hiking apps, and our Sauna, a `WRIST_MOTION` event makes the app's own service call `backlightOn()` (100%, 5 s), which implies the kernel does not do it for an app. Whether it honours the request **from a face** is untested: it is the first question for F0b (see "The backlight on a raise") |
| The daily sensors and `BATTERY_METRICS` connect for a face | **Yes** (seen) |
| The wrist subscription's battery cost | **No cost seen, not excluded** (see "Battery") |
| A resident face stops the big apps opening | **Not seen**: no app failed to open that the logs show (Jon to confirm). But the face itself was **stopped once** (see "Lifecycle") |

### What the shared folder holds (the real contents are in the scan dumps)

- `HybridX/` has **25 entries**, twice our twelve names: each family file's `.bak`, `training_vo2_0..2.json`,
  `trail_vo2_0.json`, `weighin_units.txt`, and two **4,096-byte `._vo2max.json` / `._stride.json` files** (macOS
  resource forks, made when files were copied to the watch from a Mac). `../SharedData` itself holds `stride.json`,
  `._stride.json` and **`focus.json` (157 bytes), which is not ours**. Jon thought it was X Training's; it is not:
  X Training's file is `HybridX/training_today.json`, nothing in this repository writes `focus.json`, and the family's
  files all carry `"v":1,"app":...`. Its content (29 Nov, Jon sent it) is `{"v":1,"set":{"g":4,"lang":0},"cd":-1,"ct":0,
  "wk":[{"d":-1,"s":0} x 7]}`: a goal of 4, seven empty day slots and a language, the look of a weekly-goal tracker
  that has recorded nothing yet. It was rewritten at 20:44:18 UTC on Saturday, the very second of a `charging` event in
  the probe's log, and at 19:16:46 on Sunday, five minutes after the next one. **Writer unknown** (a store app or UNA's
  own, not ours); the face never reads it. To find out: the folder names under `Apps/` on the watch's drive.
  **The complete logs add a pattern:** it was rewritten 1 s before the probe's start at 19:16:46, 19:35:32 and
  19:45:54 on Sunday, each right after a USB connection ended, and at 20:44:18 on Saturday at a `charging` event;
  not at the last two starts (20:49, 20:53). So it follows USB and charging, which points at the watch's own software
  and not at any app of ours.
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

- **The face's service was stopped (`COMMAND_APP_STOP`) at Fri 13:56:07, 19 seconds before X Training's run began
  recording (13:56:26, in `act_training.json`), and restarted by itself at 15:29:01**, after the run was saved (15:25)
  and the app closed. 94 minutes of no log. The GUI's resume and suspend before and after were normal.
  **Jon's answers (29 Nov):** Friday was X Training; Saturday's gym session was recorded by X Workout
  (`act_workout.json`, 07:31 to 09:09; Jon called it "X Training in the gym", the file says X Workout); Sunday's was
  X Run (08:43, 13 minutes). **Neither Saturday nor Sunday stopped the face**: the service kept running and the GUI got
  no ticks (zero-tick minutes), as designed. So of three apps seen, **only X Training stopped it, once**: one observation,
  not a pattern. **Why is not known.** Memory is a guess (the SDK says a launch that does not fit fails rather than
  evicts, which is not what happened here), and whether Sunday's run was outdoors is not recorded, so GPS is not
  excluded either. Checks that cost nothing: start an X Training session again with the face selected and see whether
  the log stops; and compare the two `.uapp`s' sizes (the CI artifact has both). For the face: it can be stopped and
  restarted by the kernel at any time, so it must not depend on anything but the shared files and the clock.
- **A second stop (Sun 29 Nov 19:46:52), found in the complete logs (1 Dec):** `COMMAND_APP_STOP` with **no
  `charging` event before it** (the other stops that evening were USB), right after a `gui_resume` and `gui_suspend`
  (an app took the screen), and **no minute row until 20:50 (64 minutes)**, when the face started again by itself with
  `charging off`. I guessed X Training (it rewrote `training_today.json` at 20:00:40); **Jon says it was a short workout in
  X Workout** (Sunday evening; no session was saved, so he discarded it or it was too short for the link). **So my guess was
  wrong.** Monday's logs add a third stop, 13:18:11, 48 s before an X Training session began recording. **The tally:**
  X Training sessions 2 of 2 stopped it (Friday, Monday); X Workout **1 of 3** (Sunday evening stopped it; Saturday's 97 minutes
  and Monday 17:19 to 17:52 did not); X Run 0 of 1. **It is not simply one app, and the cause is not known** (memory at the
  moment of launch, or what else was loaded, are guesses). What is certain: the face's service dies when an app comes to
  the front, sometimes, and starts again by itself afterwards; the real face must be built for it.
- Every USB connection stopped the service the same way (8 starts, 8 `COMMAND_APP_STOP`, the last six within a
  minute of `charging on`), and it **always came back by itself** when the cable came out.
- It **restarted by itself** after that run and after the flat-battery reboot. After USB (Sunday 19:11 the log ends)
  is not yet known: the next logs will say.
- **A probe flaw:** `gui_resume` and `gui_suspend` are logged together, in that order, when the face comes back from
  an app, because a GUI that is not ticked handles its flags only on its first tick. Their order and timing mean
  nothing; the minute rows' tick counts are the reliable signal. Not worth fixing.
- **A scan on every resume** (251 of 308) is harmless (a few milliseconds, files opened one at a time) but the face
  should debounce: the signature changed only seven times in three days.

### The backlight on a raise (Jon, 29 Nov: it does not light; the SDK says why)

- The probe subscribes to `WRIST_MOTION` and logs it, and **never asks for the backlight**, so the screen stays dark.
  In the SDK's Running, Cycling and Hiking apps (`Docs/Examples/Running-Architecture.md`, "WRIST_MOTION Backlight
  Activation") and our X Sauna (`Service::backlightOn`), the app's own service does it: on `WRIST_MOTION` it sends
  `RequestBacklightSet` (brightness 100, `autoOffTimeoutMs` 5000). `Docs/writing-a-clockface.md` says nothing about it.
- **Unknown, and the first thing to find out:** whether the kernel honours that request from a *face's* service. Jon's
  wording ("with this face") implies his other faces do light on a raise, so something does it for them: the kernel for
  built-in faces, or each face asking. A face that cannot get the screen to light on a raise would not be usable, so this
  decides the design.
- **What the SDK calls the sensor:** "the physical `WRIST_MOTION` sensor handles the watch-look gesture"
  (`WristTiltDetector.hpp`). In our logs it also fired about 9 an hour asleep (46 between 00:00 and 06:00) and in bursts,
  so it is a motion trigger of the IMU, not a certain "looking at it". Lighting the screen at 100% for 5 seconds on every
  one would light it about nine times an hour while Jon sleeps. A face needs **debounce** (at least 10 s between lights),
  **quiet hours** (no light at night, from the clock; later the watch's own sleep time if it exposes one), and a short
  timeout (3 s, not 5).
- The software alternative, RunLVGL's `WristTiltDetector`, needs `FUSION_RAW` at 100 Hz, which Running keeps only while
  tracking. **Too costly for a resident face; not planned.**
- **Battery cost of the light is unmeasured.** The minute rows give an average discharge in mA per minute, so a day
  with the light on a raise against a day without would show it (as the wrist test did).

**F0b, the proposal (Jon to agree before anything is built; it starts in plan mode):** a small change to the probe, not
a new one.
1. On `WRIST_MOTION` in "light" mode, the service sends `RequestBacklightSet` (100%, a timeout from `mode.txt`,
   default 3 s), debounced to once in 10 s and silent between 22:00 and 06:00 local. It logs every request it sends and
   every one it skips, and why.
2. Light mode alternates by local day like the wrist mode does, so the minute rows can price it; `mode.txt` can force it.
3. Jon's test is five lines: raise the wrist in the dark ten times, say whether it lit, whether it lit **by itself**,
   whether the time was right, whether 3 s feels long enough or short.
4. The screen's ring may also be retuned to the colours that were hard to tell apart in the photo, to be decided when
   the first look at the real panel is reviewed (the SDK's palette has four levels a channel).

### Gate F0b: built (29 November 2026; not yet on a watch)

**Status (1 December): 0.2.0 ran on the watch from Sunday 29 Nov 21:50 to Tuesday 1 Dec 20:59** (first results below).
Jon had copied `ClockProbe_0.2.0.uapp` into `Apps/SharedData` by mistake, **and the watch installed and ran it from there**:
the probe's folder is then `SharedData` itself (its logs are in `SharedData/Logs`, and its `../SharedData` listing shows
`Logs/` and the package). I first wrote that "the watch never saw it as an app": **that was wrong**, corrected here and in
`PROBE.md`. The watch installs a face from any folder under `Apps/`; nothing broke, so Jon left it there.

#### Gate F0b: first results (Jon's logs, 29 Nov 21:50 to 1 Dec 20:59)

- **The rules held.** 366 wrist decisions. On Monday 30 Nov (light on): **98 requests sent, every one `send_ok=1`, all between
  06:00 and 22:00**; 45 held back as quiet (every one between 00:00 and 06:00), 16 as too soon, and **34 as hidden, 25 of them
  while X Workout was running (17:19 to 17:52): the "GUI reported within 8 s" test did keep the face from lighting the screen
  under another app.** On the two off days (Sun, Tue): 100 control raises, 73 skipped as off.
- **The current windows work, but the gauge is coarse.** 89 windows written, none failed (`BATTERY_METRICS` accepts one reading a
  second and goes back to once a minute). **The gauge refreshes its current only every 4 to 5 seconds** (a window of 9 readings
  held 2.3 different values), so a window sees about two fresh readings and can miss a 3 s light.
- **After a request: peaks up to 43 mA; with no request: never above 14 mA.** Sent windows: 73, peak median 8.4 mA, 13 at 15 mA or
  more (largest 43.4, 41.1, 38.3, 33.8, 29.1, 25.3 mA: the SDK's 20 to 50 mA backlight range), 8 at 20 or more. Control windows:
  15, largest 13.9 mA, **none at 15 or more** (one-sided Fisher exact p = 0.072). **That is suggestive, not conclusive**: a 3 s
  light should be caught in about two windows in three if it lit every time, and 18% were. Either it did not light every time or
  the gauge lags; the screen itself is Jon's to say. `probe_report.py` section 9 was corrected to say only this (its first version
  claimed "the kernel acted"; it used a 5 mA threshold that the baseline's own spikes cross).
- **Battery.** Quiet minutes, light on 1,057 against off 1,242: on minus off **+0.15 mA, 95% interval -0.26 to +0.58** (24 hours
  each): no whole-day cost seen, with about 100 lights on the day. Even 30 mA for 3 s a time is 0.1 mA averaged over the day.
- **The face was stopped three times in these days, by two different apps.** Mon 13:18:11 `COMMAND_APP_STOP` with no USB, **48 s
  before X Training's session was recorded from 13:18:59** (Friday: 19 s); it started again at 14:19:15, two minutes after the
  session was saved (14:17:10). Sunday 19:46:52 was **X Workout** (Jon: a short workout). X Workout on Monday 17:19 and X Run
  on Sunday morning did **not** stop it. Not one app, and not known why (see "Lifecycle").
- **Windows are capped per process, not per day** (`CurrentBurst` lives in the service): Monday's three starts allowed 74
  sent windows against the cap of 30. Harmless; noted.
- **Jon's notes (2 Dec): "Lift to raise works well."** That is the answer to the first question: with 0.2.0 the screen lights
  when he lifts his wrist, which F0 said it did not. With the kernel accepting all 98 requests and the current peaks above, **a
  face can light the screen on a raise by asking for it**. **Not yet said:** whether it also lit on a light-**off** day (Sunday
  night, Tuesday). It should not have (no control window rose above 14 mA); if it did, something else lights it and the
  request is redundant. And how long it stayed lit and whether the time was already right.

**Had his notes been ambiguous, a sharper test needs no rebuild (not needed now):** `light.txt` containing `on 8000 0 0` (an 8 s light, no
quiet hours) makes every window span at least one gauge refresh, so a lit screen must show 20 mA or more in nearly every
window and an ignored request must not.

Jon agreed to the plan above ("let's go ahead with building it further"). **Probe version 0.2.0**, one change to
the face and nothing in the design:

- **Pure core, header-only, 31 new host tests** (`Tests/Host/LightTest.cpp`; 103 pass in all):
  - `LightPolicy.hpp`: `light.txt` (`on|off|auto [timeoutMs [quietFrom [quietTo]]]`, junk is Auto with the defaults,
    the timeout clamps to 1000 to 10000 ms, an hour above 23 ends the line), `lightOn` (Auto is on for an **odd**
    local day, so with the wrist's even-day alternation the wrist always listens), `inQuietHours` (wraps midnight;
    equal is none), `decideLight` (off, no clock, charging, quiet, hidden, debounce, in that order) and
    `isControlRaise`;
  - `LightLog.hpp`: the day's counts by outcome and the age of the last light;
  - `CurrentBurst.hpp`: a ten-second window of up to ten (time, mA x 100) samples, a daily cap (30 after a request,
    10 control), one at a time, and the event text (integers only).
- **Service:** on `WRIST_MOTION` it decides, then sends `RequestBacklightSet` (brightness 100, the timeout) only when
  every rule allows. **"The face is in front" means its GUI reported within 8 s** (it reports every 5 s only while on
  screen; a hidden face is not ticked). A raise on a light-off day that would otherwise have been lit starts a
  **control** window. Each window sets `BATTERY_METRICS` to one reading a second, then back to one a minute (a
  connection's period cannot change while connected, and `disconnect()` keeps the handle, read in the SDK's
  `SensorConnection.cpp`). The loop's wait is shortened to the window's end. Everything is logged: `light_mode`,
  `light` (`sent send_ok=1 timeout_ms=3000 burst=1 raises=7`, `skip=<reason>`, `control`), `burst` (`kind=sent n=10
  dropped=0 peak=-4120 s=0/-55;1000/-4120;...`, mA x 100) and `burst_failed`. The minute rows gain `light_mode` and
  `lit_today` **at the end**, so F0's logs still read.
- **Screen:** row 4 reads `Wrist 7 lit 3 12s ago` on a light day (green once a light was sent, amber if raises came and
  none was), as before otherwise. The audit (`audit.py`) measures the widest forms against the disc: all fit.
- **`probe_report.py` section 9:** the day-by-day outcomes, the windows (peak current after a request against a control,
  seconds lit, charge above the quiet baseline per light) and the quiet-minute battery by light mode with the wrist
  test's bootstrap. The F0 report on Jon's real logs is **byte for byte unchanged** (the shared analysis was
  refactored and diffed), and section 9 says "no light lines" on them.
- Also: the clock text's `snprintf` (a compiler warning that was already there) now cuts each field to two digits.

**Verified in the container.** Host tests (103), the audit, the simulator build with no warnings, and
`docs/experiments/sim_probe.sh` in three scenarios on a pretend watch: the light on (the first of three raises a second
apart sends, the next two are `skip=debounce`, and **the SDK's mock kernel logs `Backlight::on, timeout = 3000`
once and `off` 3 s later**, so the request reaches the kernel as built); a light-off day (`control`, then
`skip=off`; no request); the quiet hours (`TZ` shifted for the simulator only: three `skip=quiet`, nothing
sent). The simulator does **not** light the screen on a raise by itself, so the only light there is ours. ARM
compile check: `ClockProbe_0.2.0.uapp` 206,660 bytes (F0: 203,308); the GUI image is unchanged (165 KB), so the
3.3 KB is the service. The largest new stack frames are `maybeLight` 192 B and `finishBurst` 336 B, on top of
`event` 384 B (its line buffer grew from 200 to 320 B for the longest burst line): the worst chain is about 1 KB below
the loop, well inside the service's 10 KB stack.

**Not verified; only the watch can say:**
- that the kernel honours the request from a face, and that the screen lights and for how long;
- that `BATTERY_METRICS` reports once a second when asked (the simulator has no current gauge, so it logs
  `burst_failed`, the fallback, and **the sampling path is only tested in the host tests with made-up readings**);
- the real current of a lit screen (the 20 to 50 mA is the SDK's table, not a measurement) and the whole-day cost;
- that "the GUI reported within 8 s" really is "the face is in front" when another app is.

If the kernel ignores the request, that is the finding (see Risks in the F0b plan): the face cannot rely on its own light.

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
| Sun 29 | an X Run, 13 min, 1.6 km, HR 122 (the scan arrived: `act_run.json`, 08:43) | 28 | 14,576 (to 19:00) | 104 |

Sunday's plan row (`training_today.json`, last written by X Training on Friday) says hills, 10 x 45 s, `status` 0:
Jon ran X Run instead, so the plan stays "to come" and the ring shows 28, a low day. X Run's VO2max went 49.7 to
**50.7** (five runs, trend `[452,479,485,497,507]`); its `utc` field is Tuesday's Trail run, which X Run counted when it
opened, not Sunday's 13 minutes.

- Seventeen days in the files have a session. Sorted loads: 32, 43, 58, 74, 84, 85, 106, 116, 127, 137, 140,
  180, 184, 184, 221, 286, 292. **Median 127, terciles 85 and 140.** The placeholder threshold of 100 would call 11 of
  17 days "high"; about 140 to 150 calls 6 of 17 high, a better spread. Streak's fitness today is about 46, so a
  **relative scale** (high is about three times fitness) would also move as you get fitter.
- Saturday shows why the choice matters: a 97-minute low-intensity workout is a low training load (58) but 62 active
  minutes. Decide: training load (what the family measures), all-day activity (what the watch measures), or both.

**Jon's answer (29 Nov): adjustable, based on fitness, and heart rate is not the whole picture for lifting.** "Saturday
was a gym lifting workout, so HR stayed low, but the load was still high (muscle fatigue); HR doesn't tell the full
picture on workouts that are lifting and strength based." This is the same weakness Streak's own load has (it is
heart-rate based); the ring only inherits it.

**Proposed, not yet agreed** (to calibrate with Jon, then F1 builds it as pure code with host tests):
1. **A day's score is the sum of its sessions' scores; a session's score is `max(heart-rate load, minutes x floor)`**,
   where the floor is per sport: 0 for runs, trail and rides (heart rate is a fair measure), and about 1.5 a minute for
   X Workout (strength, circuit, free) as a placeholder. The floor only lifts long, low-heart-rate sessions; it never
   lowers a score.
2. **The thresholds follow fitness.** "High" is a multiple of Streak's fitness figure (about 46 now, so about 138: three
   times), "low" a fraction of it (say 0.65 times, about 30). As Jon gets fitter the bar rises; the multiples are the
   adjustable part (a setting on the phone later, constants until then).
3. **A day with no session could still tell a walking day from a sofa day**: the watch's own steps and active minutes
   could tint a *none* segment faintly. Left for F1 to decide; the probe's `days.csv` gives the numbers.
4. A **session-effort field** (how hard did that feel, 1 to 5) in X Workout's own summary would be the honest answer
   for strength work, and the score would use it instead of the floor. It is a change to X Workout and the link, so it is
   a question for Jon, not part of this phase.

How the placeholder floor (1.5 a minute) treats Jon's 16 X Workout sessions (the three oldest have load 0 because the
load field did not exist yet):

| Session | Minutes | Avg HR | Load | Floor | Score | Ring |
|---|---|---|---|---|---|---|
| Wed 28 Oct | 62 | 76 | 0 | 94 | 94 | low |
| Thu 29 Oct | 44 | 105 | 0 | 66 | 66 | low |
| Thu 5 Nov | 59 | 116 | 87 | 88 | 88 | low |
| Tue 10 Nov | 93 | 101 | 74 | 139 | 139 | **high** (just) |
| Mon 16 Nov | 72 | 109 | 85 | 109 | 109 | low |
| Mon 16 Nov | 30 | 127 | 64 | 45 | 64 | low |
| Sat 21 Nov | 78 | 108 | 84 | 117 | 117 | low |
| Sat 28 Nov | 97 | 91 | 58 | 146 | 146 | **high** |

(Eight of the sixteen; the short ones, 3 to 19 minutes, stay under 30 and are not shown.) Saturday and 10 November
become "high"; the 60 to 80 minute sessions stay "low". **Whether that matches how those sessions felt is what Jon must
say**: the number 1.5 is a guess and the table is the way to correct it.

### Still to ask Jon

Answered 29 November: (1) Friday X Training, Saturday X Workout (Jon said "X Training in the gym"), Sunday X Run;
(2) every app worked as expected; (3) the screen does not light on a raise, on any day (see "The backlight on a
raise"); (4) the Sunday scan arrived; (5) Jon thought `focus.json` was X Training's, which the files do not support.

Still open:
1. Sunday's stretches at 17:45 to 19:11: which app, and was the run outdoors?
2. ~~Did the probe come back by itself after USB?~~ **Answered (Jon, 29 Nov):** the two starts after Sunday 19:11
   (19:16 and 19:35) were the watch plugged into his phone to fetch the logs. So **it does restart by itself after
   a connection**, twice here.
3. Which apps and faces are installed that could write `focus.json` (the folder names under `Apps/` on the drive)?
   It follows USB and charging (see its entry above), so it may be the watch's own software.
4. The activity-level numbers: does the table under "The activity-level decision" match how those sessions felt?
5. Go-ahead for F0b (the backlight test), or straight to F1 with the light as an open risk.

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
- **Activity level.** Direction from Jon (29 Nov): adjustable, relative to fitness, and not heart rate alone for
  lifting and strength work. A concrete rule is proposed under "The activity-level decision"; its numbers are
  placeholders until Jon has said how his real sessions felt.
- **The backlight on a raise.** Unsolved: the probe never asked for it. F0b is proposed (see "The backlight on a
  raise") and waits for Jon's go-ahead; the face cannot be designed around a light that may not be available.
- **Which of the concept's moods ship.** Decide at F1.

## Design notes kept for F1 and F2

- **Refresh on the resume edge.** The family writes its files only when an activity is saved, which ends with
  leaving the app, which resumes the face. So the face needs no timer to stay current: re-read on resume and at
  midnight. The probe's GUI asks the service to resend everything on each resume, as `Docs/writing-a-clockface.md`
  requires.
- **Reuse the family's readers, not new ones.** F1 builds on the copies the probe already holds.
- **Never subscribe to what the face does not draw.** A `HEART_RATE` subscription keeps the optical sensor
  powered; the probe takes none.
