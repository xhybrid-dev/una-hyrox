# HybridX Trail: Notes

The running log for the breadcrumb-navigation app: SDK findings, decisions and
open questions. Same conventions as the other apps' NOTES: evidence first,
file:line citations into `una-sdk/` at the pinned commit (`a7a995a1`), nothing
claimed that wasn't read.

---

## Why this project exists, and why it's separate

Jon coaches runners and trail runners as well as HYROX athletes, and wants
breadcrumb navigation like the older and entry-level Garmins: load a GPX, follow
the line. It is its own app, like Streak and Intervals, not a Race feature.

## Research pass: what the platform can and can't do (26 September 2026)

### No navigation in the SDK, but the parts are there

Nothing in the SDK imports a route, follows one or alerts off course. What it
has:

- **GPS position:** `GPS_LOCATION` (0x110), precision, valid flag, lat, lon,
  alt as `float` (`Docs/SensorsLayer.md:41`, parser
  `SensorDataParserGpsLocation.hpp`). RunLVGL connects it at period 1000,
  latency 1000 (`Examples/Apps/RunLVGL/Software/Libs/Header/Service.hpp:39-40`).
- **Compass:** `MAGNETIC_FIELD` (0x30) with a `MAG_CALIBRATED` flag, and a
  level bearing (`getAzimuthDeg`) and a tilt-compensated one
  (`getAzimuthDegTilted`, which takes an accelerometer sample)
  (`Docs/SensorsLayer.md:140-212`). **Magnetic north only: "No declination is
  applied"** (`SensorDataParserMagneticField.hpp:40`).
- **Track drawing:** `SDK::TrackMapBuilder` fits a whole track to a size and
  can rotate it (`Libs/Header/SDK/TrackMap/TrackMapBuilder.hpp`). Its screen
  points are `uint8_t`, and it uses `std::vector`. RunLVGL's LVGL GUI has a
  `Widgets::Map` that draws one as an `lv_line`
  (`RunLVGL/Software/Apps/LVGL-GUI/gui/src/widgets/Widgets.cpp:260-298`). Good
  for a whole-route overview; the zoomed, centred-on-you view needs our own
  projection (`MapView`, brief section 5).
- **Files:** `IFileSystem` is sandbox-rooted per app, `"/"` being the app's own
  folder (`Docs/app-config-fields.md:27`), with directory listing, open, read,
  seek (`Libs/Header/SDK/Interfaces/IFileSystem.hpp`).

### USB delivery into an app's folder is a documented, supported path

- Apps are installed by copying over USB mass storage into `Apps/<AppName>/`
  (`Docs/deploy.md:5-11`).
- The SDK says an app's folder is "readable over USB mass storage and over BLE"
  (`Docs/app-config-fields.md:43-44`), that a values file "can also arrive from
  a hand edit over USB" (`:325`) and that "a user can delete it over USB"
  (`:498`).
- This repo already relies on it: Streak's and Intervals' probes read their
  logs back over USB (`hybridx-streak/docs/PROBE.md`).

Not documented: **whether an app sees a file copied in over USB without a power
cycle.** A power cycle is documented after installing an app, not after adding
a data file. The probe asks (PROBE.md, step 4).

### What the platform can't do

- **No map tiles or street data:** no renderer, and a route line plus a marker
  is all the memory and display suit.
- **No turn-by-turn:** that needs cue points worked out off the watch. Possible
  later if a converter creates them; out of scope.
- **Phone delivery of a GPX:** UNA's phone app writes only an app's `configFile`
  (`Docs/app-config-json.md:220`); its settings fields are scalars, at most 32
  of them (`Docs/app-config-fields.md`, section 8). That's one waypoint, not a
  route. The BLE File Transfer Service can write any file
  (`Docs/BLE-File-Transfer-Service.md`), but needs a bonded, encrypted link and
  a sender we'd have to build: HybridX Intervals' probe is testing exactly that
  transport. Draft request to UNA: `UNA_GPX_REQUEST.md`.

### Sensor connection period: the docs disagree with RunLVGL

`SensorConnection.hpp:45` says the period's unit is "defined by the driver".
`Docs/SensorsLayer.md:111,163` connects the accelerometer and magnetometer with
`0.1f`; RunLVGL connects GPS at `1000` and its fusion sensor at
`1000.0f / skFusionSampleRateHz` (`RunLVGL/.../Service.cpp:75`), which reads as
milliseconds. The probe follows RunLVGL: GPS 1000, compass and accelerometer 200
(5 Hz). If the compass sample count in `probe.txt` is far from ~5 per second,
the unit is something else. **Not logged as an SDK conflict yet**: it's an
ambiguity, and the probe will say which reading is right.

## Decision: GPX read on the watch, as exported

Recommended to Jon and taken for T0: the watch reads the GPX file exactly as
exported, with no laptop tool. The alternative, converting to a compact format
on a PC first, adds a step athletes would get wrong. It costs a streaming
parser (`GpxReader`), which is small and fully host-tested.

## Decision: coordinates as integer degrees x 10^7

A float holds about 7 significant digits: at latitude 54 its step is about
0.4 m, and near longitude 180 up to 1.7 m, so subtracting two floats a few
metres apart loses much of the difference.
The core stores points as `int32` degrees x 10^7 (`GeoPoint.hpp`), takes
differences in integers, and only then uses float. 8 bytes a point. The SDK's
`float` degrees are converted once, as each GPS sample arrives.

## Decision: route size is fixed; long routes are thinned evenly

`RouteBuilder` keeps points at least 10 m apart and, if its array fills,
doubles the spacing and thins what it has in place, so any file fits. Length
and ascent come from every point in the file, so thinning never changes them.
The probe uses 2,000 points (16 KB); the real figure is set at Gate T0 from the
memory measurement.

## T0: the probe (built 26 September 2026)

- **What:** `Tools/Probe`, `HXTrailProbe` (`APP_ID 0BFC65580EBE7A2B`, a
  development ID: the first 16 hex digits of md5("HXTrailProbe")). Steps for Jon:
  `PROBE.md`.
- **Built from:** HybridX Intervals' probe: the same service/GUI shape, fonts,
  simulator and `FlatFileSystem` test fake. The route check uses the real app's
  core (`Software/Libs/Core`), so T0 tests the code T1 builds on.
- **Verified here:**
  - 37 host tests pass (`Tests/Host`): GPX parsing at chunk sizes from 1 to
    512 bytes, single quotes, CRLF, namespaces, comments, CDATA, entities, bad
    and out-of-range points, long tags; thinning, length and ascent; distance
    to a route; the folder check, including macOS's `._` files.
  - The watch target builds (local ARM compiler with syscall stubs: a compile
    check only; the `.uapp` for the watch comes from CI). Service image:
    `.text` 18,200 B, `.bss` 25,944 B (of which 16,000 is the route),
    `.stack` 10,240 B.
  - The simulator reads the 1.2 MB, 5,001-point loop from `make_test_gpx.py`
    in 16 ms on a PC: 10,053 m, 1,001 points kept at 10 m spacing, 80 m
    ascent, all as expected. The simulator has no magnetometer (connect fails,
    as the screen shows) and its GPS circles a stadium elsewhere, so its
    off-route figure is thousands of km.
- **Not verifiable without a watch:** everything Gate T0 asks.

## Gate T0: run 1, on Jon's watch (28 September 2026)

`AR_Ham2Lyme_50k_26.gpx` (an Anquet/UKC-style trail race route, 50 km, in
Dorset/Devon), copied into `Apps/HXTrailProbe/Routes/` and opened once, no
separate install-then-cycle step recorded: **GO on the first ever run.**
Evidence: `probe.txt`, `probe-history.txt`, one photo.

| Check | Result |
|---|---|
| GPX read | 128,857 bytes, 1,418 `trkpt`, 0 bad, 1 long tag (an extra attribute past 256 B, harmless), in **334 ms** |
| Route built | 1,190 of 1,418 points kept **at the starting 10 m spacing** — thinning barely engaged; 49,504 m, 845 m ascent |
| Memory | largest single allocation **510 KB** |
| GPS | first fix at **27 s**, precision reported 0.7-1.4 m (tight; the sensor's own claim, not independently checked) |
| Compass | **never calibrated**: 807 samples over 129 s, 0 with `MAG_CALIBRATED` set. Bearing and tilted bearing stayed `-1` throughout |
| Off route | steady ~24.3-24.4 km — the watch was nowhere near the Dorset route, so this is the maths working correctly, not a fault |

**Reading:**

- **USB delivery works, and fast.** No power cycle appears to have been needed
  to see a GPX dropped straight into a freshly created `Routes/` — worth
  Jon confirming explicitly next time, but nothing in the run history suggests
  otherwise (a single run, straight to GO).
- **A real 50 km ultra route is only 1,418 raw points** (one every ~35 m) —
  nowhere near the 2,000-point/16 KB cap set in the probe. `RouteBuilder`'s
  thinning stayed at its starting 10 m spacing the whole way. This suggests
  planner-exported GPX (as opposed to a densely recorded track) is naturally
  sparse, and 2,000 points has real headroom for longer routes too.
- **334 ms to parse and thin 126 KB is well inside "instant"** — no
  `RouteCache` needed at T1 (brief §5) unless a much denser file is tried.
- **510 KB free is far more than the ~16 KB route needs** — memory is not a
  constraint at this route size.
- **The compass never calibrated in over two minutes of normal outdoor use.**
  This is the one real open question for heading-up (brief F5): either the
  watch needs an explicit calibration gesture the SDK doesn't document (a
  figure-of-eight motion is the common pattern on other platforms), or
  calibration takes longer than tested, or GPS course-over-ground has to be
  the primary heading-up source with the compass as a fallback once/if it
  calibrates. Needs a UNA question (brief §8) and a longer/gestured retest.

## Gate T0: **GO.** T1 can start.

Decisions from this run:
- Route point cap: keep 2,000 for now — real routes use far fewer.
- `RouteCache`: not needed yet; revisit only if a denser file is slow.
- Heading-up source: default to **GPS course over ground**, not the compass,
  until calibration is understood. Compass can enhance it later if calibrated.

## Open

- [ ] Confirm with Jon: was a power cycle needed at any point to see the GPX?
- [ ] Try a figure-of-eight motion with the watch, then re-run the probe, to
      see if that calibrates the compass.
- [ ] Ask UNA how compass calibration is meant to be triggered (brief §8).

## T1: the route core (28 September 2026)

Pure C++ in `Software/Libs/Core`, no kernel, all host-tested (73 tests in
`Tests/Host`, synthetic routes and runs from `support/RunSim.hpp`).

| Part | Job |
|---|---|
| `RouteTracker` | Matches each fix to the route: distance done, remaining, off-route distance, finish |
| `OffCourse` | When to buzz: the alert state machine |
| `CourseOverGround` | Direction of travel from GPS, for the heading-up map |
| `MapView` | The route as clipped screen lines around the runner, at a zoom and rotation; whole-route fit |
| `GeoPoint` | gained `bearingDeg`, `offsetM`, `projectOntoSegmentM` |

### T1.1 How the tracker avoids jumping legs

Matching a fix to the nearest point anywhere fails on exactly the routes trail
runners use: a loop's start and finish are the same place, an out-and-back
runs one path twice, a figure-of-eight crosses itself. The tracker searches a
window around its last match (150 m back, 600 m ahead) and scores each
candidate as *metres off the route + 0.2 x metres from where the runner is
expected to be along it*, where "expected" is the last match plus the recent
progress per fix, and being behind that costs double. At the first lock the
along part is simply the distance from the start, so a loop starts at its
start. It leaves the window only when the runner is clearly (30 m) nearer
another part of the route: a shortcut, or a wrong turn that rejoins.

**Tried and dropped:** using the GPS direction of travel to tell the two legs
of an out-and-back apart. With +-8 m of noise per fix at 3 m/s, a heading from
10 m of movement swung between 29, 85, 239 and 343 degrees on a straight run,
and put the runner on the return leg 600 m ahead. Expected progress is far
steadier. `CourseOverGround` stays, for the map only.

**Known and accepted:** with noise, a fix inside a sharp corner projects back
onto the incoming segment by up to ~12 m (geometry, not a wrong leg). Tests
check progress stays within 20 m of the true distance on noisy figure-of-eights
and parallel out-and-backs.

### T1.2 The alert, as a runner would see it (for Jon to agree, Gate T1)

Each line is a host test (`OffCourseTest.cpp`):

1. **Walking to the start**, 800 m away for ten minutes: **no buzz**. Nothing
   happens until you first reach the route.
2. **A wrong turn:** 5 seconds more than **50 m** from the line, **one buzz**
   ("Off course"). While you stay off, **a reminder every minute**. Once back
   within **30 m** for 3 seconds, **a different buzz** ("Back on course").
3. **A GPS spike under trees**, 90 m off for 4 seconds, twice: **no buzz**.
4. **A switchback that doesn't match the GPX**, wobbling 35-48 m off: **no
   buzz**, ever. And once genuinely off, wobbling 35-48 m doesn't clear it:
   you have to be within 30 m.
5. **Bad fixes** (the GPS itself says +-40 m): ignored completely, and a single
   bad fix restarts the 5-second count.
6. **After the finish:** **one "Finished" buzz**, then nothing, whatever you
   do next (walking to the car park).
7. The whole chain on a real-shaped wrong turn (miss a turn at 300 m, 650 m
   detour, rejoin at 700 m): off, three reminders, back on, finished.

The numbers (50 m, 30 m, 5 s, 3 s, 60 s, 25 m) are one `Config` struct:
changing any is one line. **Jon to confirm or change them.** (Changed after the
first field test: off at 20 m, back within 12 m, fixes worse than 20 m ignored.
See "T4: the first field test's amendments".)

### T1.3 Map

`MapView` projects the route around the runner with zoom levels of 100 m,
250 m, 500 m, 1 km and 2.5 km from the runner to the edge of the round screen,
north-up or turned to the heading. Segments are clipped to the screen, a route
that leaves and re-enters becomes separate lines, and points closer than 2 px
are dropped. At most 512 points in 16 lines per frame (2 KB, fixed); a busier
view is cut short and flagged, never overflowed. `fit()` frames the whole
route inside the circle, north-up, for the route preview.

### Gate T1

- [x] Host tests pass: 73 (T0's 37 plus 36 new).
- [ ] Jon agrees the alert behaviour (T1.2), or gives new numbers.

## T2: the service (28 September 2026)

### T2.1 Started from RunLVGL, unchanged first

`Software/` is a verbatim copy of the SDK's RunLVGL (commit `a7a995a1`),
committed on its own, so every Trail change is a readable diff against UNA's
original: the LVGL GUI in `Apps/LVGL-GUI`, the service in `Libs/App`. Trail is
an `Activity` app (it records runs, as RunLVGL does), `HybridXTrail`, APP_ID
`71ABD15ED7526601` (development: the first 16 hex of md5("HybridXTrail")),
versioned from `trail-v*` tags (`Software/cmake/trail-version.cmake`, as
Streak's). The GUI also compiles the route core, for the map.

### T2.2 Navigator

All the route work sits in `Core/Navigator` (pure over `IFileSystem`, 9 host
tests), so the service diff stays small:

- **`scan()`** lists `Routes/` and summarises each GPX (name, length, climb).
  Summaries are cached in `routes.idx`, so an unchanged file is never parsed
  twice: a second app start parses nothing. Sorted by name.
- **`load()`** reads one route into 2,000 fixed points and remembers the
  choice in `route.sel`; **`restoreSelection()`** brings it back next time.
- **`update()`** runs the tracker, the heading and the alert for one fix. The
  alert only runs while an activity runs: frozen on the start screen and while
  paused.

26 KB in all, so it lives in static storage (`Service.cpp`), not in the
Service object on the 10 KB service stack.

### T2.3 The service's changes

- On start: `scan()`, `restoreSelection()`.
- Every second: a new GPS fix (by its timestamp) goes to `Navigator::update`
  with the GPS's precision; an alert buzzes and is sent to the GUI; a
  `NavUpdate` goes to the GUI.
- Alerts: **off course**: backlight, 3 x 300 ms beeps, 2 x 750 ms vibration;
  **reminder**: one of each; **back on**: two short beeps and a double click
  (short and different: good news); **finished**: as RunLVGL's lap end, with
  a 1 s vibration.
- A new activity resets progress to the start of the route.
- Messages 0x20-0x25 (`Commands.hpp`): the route list and the route travel as
  pointers into the service's static storage, as RunLVGL's own Summary does
  (no MMU: the app's two processes share memory); the GUI copies them. The
  route is only changed on the start screen, never during an activity.

### T2.4 Found in the simulator: a runner drifting off "finished"

`Tools/TestRoutes/make_sim_routes.py` draws routes on the SDK simulator's own
400 m stadium track. On `sim-wrong-turn.gpx` (an out-and-back 10 m wide that
the lapping runner leaves at the first bend) the first run logged "went off"
and then, 24 s later, **"finished" 57 m from the route**. Reproduced on the
host (`RouteTrackerTest.DriftingAwayNearAReturnLegNeverJumpsToIt`): drifting
56 m away, the runner was matched to the return leg 545 m ahead (within the
60 m reach, and nothing nearer), and later to the finish.

Fixed in `RouteTracker`: a match far along the route (more than 30 m back, or
further ahead than 7 m/s since the last match) needs the runner within 20 m of
the route there; and the finish needs the runner within 30 m of it. A real
shortcut or rejoin still works: the runner is on the route when they rejoin it.

### T2.5 Verified

- 85 host tests pass.
- Watch target builds (local compile check; the watch `.uapp` comes from CI).
- Simulator, end to end (`docs/experiments/sim_run.sh sim-wrong-turn.gpx 90`):
  route restored, "went off (61 m off)", "back on (20 m off)" when the runner
  rejoins at the start, and the activity saved as a FIT file.
- CI now builds the app as well as the probe.

The screens are still RunLVGL's: choosing a route and seeing the map is T3.

## T3: the screens (28 September 2026)

### T3.1 What there is

Screenshots of every step: `docs/screens/` (made by
`docs/experiments/capture_screens.sh`, which drives the simulator).

- **Start screen:** RunLVGL's wheel, with Intervals replaced by **Route**; its
  hint is the route in use (amber) or "No route".
- **Route list:** "No route" (a plain run), then the routes on the watch by
  name with distance and climb ("1.19 km, 0 m up"; "can't read this file" in
  red for a broken GPX), then "Add routes" (copy GPX by USB). Back from a
  preview, it opens on the route previewed.
- **Route preview:** the whole route, north-up (amber line, lime start, red
  finish), its name and summary. R1 keeps it, R2 goes back and restores the
  route chosen before.
- **Run faces** (L1/L2), with a route: **near map** (250 m to the edge),
  **far map** (1 km), **navigation** (to go, done, route length, on/off course,
  metres from the line), then RunLVGL's totals, lap and status faces. The maps
  are heading-up once the runner is moving (north-up before), with a white
  arrow a little below centre, an "N" marker, and "x to go" (or "start x m"
  before joining the route).
- **Alerts:** going off course jumps to the near map and shows a red
  "OFF COURSE 61 m" banner over every face until back on; then a green
  "BACK ON COURSE" for 4 s; at the finish "ROUTE COMPLETE" for 8 s. Buzz and
  beep patterns as T2.3.

### T3.2 LVGL's pool: one screen, one face at a time

The SDK's `lv_conf.h` fixes LVGL's pool at 40 KB (about 36 KB usable).
Starting a run crashed the simulator: RunLVGL builds the next screen before
freeing the last, and its four run faces alone take about 24 KB, so the start
screen (18 KB) plus the run screen with maps did not fit. Two changes, both in
our copy of RunLVGL (the SDK is untouched):

- `ScreenManager` frees the old screen before building the new one (the new,
  empty screen is loaded first, all inside one LVGL tick, so nothing flickers).
- `TrackScreen` builds only the face on display; paging deletes it and builds
  the next (about 10-14 KB per run screen; no growth over repeated paging).

Measured peak over the whole walkthrough: 82 % (RunLVGL's own summary screen,
28.5 KB). Every screen and face change logs `LVGL pool (...)`.

### T3.3 Text on a watch with ASCII fonts

- Route names are UTF-8; the fonts are ASCII. `Core/TextFold` folds accents
  (Welsh ŵ, ŷ; é, ü, ł...), dashes and curly quotes to ASCII (host-tested).
- Long names step down the font (SemiBold 30, 25, 20, Medium 18) and are cut
  with ".." only if they still do not fit.
- The 40 pt number faces are digits only (RunLVGL's `gen_assets.py`), so the
  navigation face prints "691" and "m" as separate labels.

### T3.4 Found in the simulator: "route complete" from a noisy fix

With the run started elsewhere on the stadium, the watch said "finished" 9 s
after going off course. On the west bend the runner passes 20 m from both the
wrong-turn route's start and its finish (10 m apart); one noisy fix put the
finish within the 20 m rejoin reach and the start just outside it.
Reproduced on the host from every start point round the track
(`TheWrongTurnRouteIsNeverFinishedFromAnywhereOnTheTrack`).

Fixed in `RouteTracker`: the finish is earned. The route is split into 64
parts; a part counts as covered only by ordinary steps (from one matched fix
to the next, at most 2 missed, at running speed). A finish needs half the
parts covered. Rejoins still move the position (a shortcut is followed) but
cover nothing, and laps of the same stretch count once
(`SkippingMostOfTheRouteIsNoFinish`; the 40 % wrong-turn test still
finishes).

**Known limit:** on a route whose legs run 10-20 m apart, a runner off course
who crosses the other leg can be placed on it, so "to go" can read wrong
until they rejoin properly. Alerts and the finish are unaffected. Real trails
rarely have parallel legs that close; the field test (T4) will tell.

### T3.5 Verified

- 95 host tests pass (TextFold 8, new tracker tests 2).
- Watch target builds with no warnings (compile check; the `.uapp` for the
  watch comes from CI).
- Simulator walkthrough (`capture_screens.sh`): list, preview, back, choose,
  start, every face, off course at 61 m (jump to map, banner), back on at
  17 m, pause, save, summary. No crash; pool peak 82 %.

Not done: RunLVGL's intervals screens are still compiled but unreachable
(harmless; tidy up later). The look is RunLVGL's; if the promo videos show a
different style, send screenshots and it can be matched.

## T3b: the promo look and features (28 September 2026)

Jon's promo slides (concept preview) set the target; the screens now follow them.
Screenshots: `docs/screens/`.

- **Colour.** Route magenta with a dim wider line beneath it for the glow; start
  a green dot, finish red; red "N"; white arrow. The Route hint on the start
  screen and RunLVGL's summary map are magenta too.
- **Run map.** "9.9 km to go" at the top under the red N; a scale bar at the
  bottom naming a round distance (200 m, 500 m, 1 km, 2 km; ft and miles when
  the watch is set to imperial).
- **Zoom on one button.** R2 on the map cycles 300 m, 750 m, 1.5 km, 3 km (the
  radius to the screen edge) and the whole route with the runner on it
  (`MapZoom.hpp`; kept in the Model). The lap button (R2) works on the other
  faces; laps are not needed on the map.
- **Heading up or north up.** Settings, "North-up map" (a toggle, kept in
  `settings.json` as `map_north_up`). Default heading-up. The heading is GPS
  direction of travel (held while standing). **Not as in the promo:** "the
  compass when you stop": the compass has never calibrated on the watch (T0),
  so it is not used.
- **Off course banner.** A yellow band across the middle, "Off course" and
  "48 m from the line", until back on; then a green "Back on course" (4 s);
  "Route complete" with the distance (8 s).
- **Run face** as in "It's a run, too": distance big, pace and time, heart
  rate, and the lap in magenta. RunLVGL's lap and status faces follow.
- **Route preview** as in "Pick a route": the name (cut to fit) above the glowing
  route, "1.19 km, 0 m up", and **R1 starts the run** on it (with the usual "no
  GPS, start anyway?" if there is no fix).
- Face order with a route: map, navigation, run, lap, status.

Not built: the promo slides' own extras (the dotted "48 m" leader line and the
"along the line" bar are slide art, not watch screens). Ascent shows 0 m for
the simulator's routes because they carry no elevation.

Verified: 95 host tests; watch target builds (compile check); the simulator
walkthrough `capture_screens.sh` (zoom cycle, off course at 50 m, back on at
18 m, save); pool peak 82 %.

## T3c: compass, turn cues, the way back, elevation (28 September 2026)

Jon's compass works now (T0's "never calibrated" was before calibrating it),
so it is used. Screenshots: `docs/screens/` (17 elevation, 21-22 the way back,
27 turn cue).

- **Heading (HeadingFusion).** GPS direction of travel above about 1.8 m/s,
  the compass below 1.2 m/s (hysteresis between). The compass is tilt-levelled
  with the accelerometer (SDK `getAzimuthDegTilted`), averaged as a vector (so
  359 and 1 make 0), and given an offset **learnt while running** (GPS heading
  minus compass, averaged slowly, only above 2.5 m/s). The SDK applies no
  declination and reports the bearing of 12 o'clock; the learnt offset covers
  both, so no declination table and no setting. Until it has learnt, the offset
  is 0 (about 1 degree in the UK). The sensors are connected only while a run
  with a route is going (battery), 5 Hz, as the probe read them. Untested on the
  watch: the simulator has no magnetometer, so only the GPS half was seen there.
- **Turn cues (TurnFinder).** A turn is a change of direction of 45 degrees or
  more over 30 m chords either side of a point, sampled every 10 m along the
  route (a grid fixed to the route, so a turn is found in the same place every
  second and cued once). The map shows "Right 120 m" from 400 m out; 50 m
  before, one cue: **left = one firm click** and one beep, **right = the double
  click** and two short beeps; a sharp turn (110 degrees+) or a U-turn (145+)
  says it twice, and a magenta "Turn right / in 50 m" band shows for 4 s.
  Cues only while an activity is running, never while off course. Limit: the
  route on the watch is thinned (10 m and up between points), so a turn is
  found to within that spacing; very long routes (wide spacing) round corners
  and gentle ones can be missed.
- **The way back.** Off course (25 m and more), the yellow band has an arrow
  pointing at the nearest part of the route, turned by the way you face (or
  true north on a north-up map), with the distance. The status also carries a
  "to the start" guide before the route is joined (not shown yet).
- **Elevation profile.** A face after Navigation, only for routes with
  elevation: the profile as a line (run part bright, to come dim, a dot where
  you are), "269 m to climb", "+95 m in 218 m" (the next climb of 25 m or
  more, dips under 8 m allowed) or "Climbing +47 m", and "Now 250 m" (the
  route's elevation at your progress, not the noisy GPS altitude). 96 bins, so
  climbs are placed to about 100-200 m. The builder now keeps elevation and
  climb-so-far per point (re-thinned with the points).
- Face order: map, navigation, elevation, run, lap, status.
- 135 host tests (40 new: fusion, turns, elevation, navigator); watch build
  clean; simulator walkthrough with the new faces.


---

## Phone delivery over BLE (29 September 2026)

### Why

USB works: Jon has copied a GPX into `Apps/HybridXTrail/Routes/` from a laptop
and, with a USB-C to USB-C cable, **from his phone** (the watch mounts as a
removable drive on both). But it relies on the user knowing that folder, which
athletes won't. The goal for release: a GPX on the phone, a tap, and it's on the
watch.

### What the platform offers (research pass)

- **Hardware** (`UNAWatch/una-hardware`, BOMs): STM32U5A5 MCU, eMMC storage,
  USB (mass storage), and a **BlueNRG-2, Bluetooth Low Energy only**. No
  Wi-Fi, no NFC. So a file reaches the watch by USB or by BLE, nothing else.
- **Watch apps have no phone channel.** No SDK interface lets an app talk to the
  phone (`Libs/Header/SDK/Interfaces/*`); an app only sees its own folder
  (`IFileSystem`). Anything from the phone must arrive as a file.
- **The BLE File Transfer Service** (`Docs/BLE-File-Transfer-Service.md`,
  service `0xFEBB`) reads and writes any file, including
  `/Apps/<AppDir>/...`. It needs a bonded, encrypted link
  (`Docs/BLE-Services-Overview.md:7-8`). This is how the UNA app writes
  `configFile` (`Docs/app-config-fields.md` §9.2).
- **UNA's config fields can't carry a route:** at most 32 fields
  (`app-config-fields.md:135`) of at most 128 bytes (`:755`), so 4 KB, typed
  in by hand.

Options weighed with Jon:

| Option | Verdict |
|---|---|
| USB from laptop or phone | Works (Jon, T0 and 29 Sep). Needs folder knowledge, so it stays a developer path |
| UNA app config fields | Not a route (above) |
| A web page (Web Bluetooth) | **No.** iPhone browsers have no Bluetooth at all. On Android, Chrome's device chooser only lists advertising devices, and the watch doesn't advertise while the UNA app is connected (test 1 below) |
| The HybridX app | Not in any store yet (a PWA for users; a personal test APK). Jon prefers not to tie this to it |
| UNA adds "send GPX to an app" to their app | The best outcome, and the only easy route for iPhone users. Asked (`UNA_GPX_REQUEST.md`, forum post) |
| **A small standalone Android app** | **Chosen as the fallback and the proof.** Test 2 shows a second app can use FTS. Built: `Tools/RouteSender` |

### Tests on Jon's phone (Android, nRF Connect, 29 September 2026)

1. **Scan:** the watch **did not appear**, even with the UNA app open. Most
   likely it stops advertising once connected. Not yet tried: the UNA app
   force-stopped, or a pairing mode on the watch.
2. **Bonded tab → Connect:** "UNA WATCH 042648" (`7B:9D:B9:72:A9:44`) is listed,
   and connecting **worked while the UNA app stayed connected**
   ("CONNECTED / BONDED"). There was no pairing prompt; the bond the UNA app
   made belongs to the phone, and Android shares the link between apps.
3. **Services the watch exposes:** `0x1801`, `0x1800`, `0x180A` (Device
   Information), `0x1805` (Current Time), `0x180F` (Battery), **`0xFEBB`**, and
   two custom services, `554e4100-a2cf-4df8-0000-7e1e48595106` and
   `554e4100-28e7-4811-0000-141f8b92ee40` (`55 4E 41` is "UNA" in ASCII: UNA's
   own, undocumented, not ours to use).
   - **Conflict with the SDK docs:** `Docs/BLE-Services-Overview.md` lists a
     Nordic UART service (`6E400001-…`), but the watch doesn't expose one.
     Nothing here needs it; it's worth mentioning to UNA.
4. **FTS characteristics:** `adaf0001` (READ) = `05-00-00-00`, so **protocol
   version 5** (fast transfer: windowed writes, `DIGEST`). `adaf0002` is NOTIFY
   and WRITE NO RESPONSE, as documented.
5. **A real FTS command from a second app:** with notifications on, Jon wrote
   `50 00 05 00 2F 41 70 70 73` (LISTDIR `/Apps`) by hand. The last reply was
   `51-01-00-00-1F-00-00-00-1F-00-00-00-…`: status OK, entry 31 of 31 with no
   name, i.e. the listing's terminator. **`/Apps` holds 31 entries, and the
   watch answered a file command from another app while the UNA app was
   connected.** (Decoded in `Tools/RouteSender/tests/.../HostTests.java`.)

**Reading:** a native phone app can reach the watch through the phone's existing
bond (no scan, no extra pairing) and use FTS. That's the whole transport a
sender needs. What's left to prove is a real write that Trail then shows
(Route Sender's test plan).

### HybridX Route Sender: the test app (`Tools/RouteSender`)

A one-screen Android app, written in plain Java with no Gradle or libraries:
- pick a GPX, or **Share → Route Sender** from any app;
- it finds the paired watch ("UNA" in the name), reads the FTS version and
  checks `/Apps/HybridXTrail` exists;
- it runs MKDIR `Routes` if missing, WRITEs the file (v5: 2 KB window with
  go-back-N; v4: stop-and-wait), then compares the watch's DIGEST (CRC-32 and
  size) against the phone's;
- a log to copy back.

Names follow Trail's own rules (`Navigator.cpp` `isGpx`, `RouteInfo::file[48]`).
The pure parts (`Fts`, `RouteFile`) have host tests, 47 checks, including
Jon's bytes above.

- **Builds:** `dl.google.com` (Google's Android SDK) is blocked from the Claude
  container, so `build.sh` also builds with Ubuntu's Android packages (API 23
  `android.jar`, `aapt2`, `dx`, `apksigner`). The source sticks to API 23
  calls, and uses the Android 13+ write and notify forms by reflection so
  that a reply can't overwrite a packet being sent. CI builds it with GitHub's
  full SDK (`.github/workflows/route-sender.yml`, artifact
  `route-sender-apk`).
- **Signing:** a test-only key in the repo (`debug.keystore`), so builds
  install over each other. A store release needs its own key, kept out of git.
- **Untested:** no emulator or watch here. Everything past the connection is
  checked only against the protocol doc and the host tests until Jon runs it.

### Route Sender run 1 (Pixel 7, Android 17, 29 September 2026)

- **What happened:** version 0.1.0 connected in about 70 ms and read MTU 220,
  then failed with "The watch has no file transfer service (0xFEBB)" 3 ms
  later, on both tries. The file was a 1.27 MB recorded activity GPX.
- **Cause (in the app, not the watch):** every GATT wait shared one
  semaphore. A second MTU callback (Android reports the link's MTU by
  itself, as well as answering the request) released it just after it was
  drained for service discovery. So the app read the service list before
  discovery had finished. nRF Connect's list shows FEBB is there.
- **Fixed in 0.1.1:** one semaphore per callback kind (MTU, discovery, read,
  write, descriptor). Discovery is also retried up to three times if FEBB is
  missing, and every attempt logs the services it saw.

### Route Sender run 2: **phone delivery works** (0.1.1, 29 September 2026)

The first end-to-end send, from a Pixel 7 with the UNA app connected:
- **Connection:** connected in 94 ms, MTU 220 (205 bytes of file per packet).
  Discovery found all eight services, FEBB included, on the first try.
  Version 5.
- **Before the write:** LISTDIR `/Apps` gave 31 entries and found
  `HybridXTrail`. `Routes/` held 3 routes (`AR_Ham2Lyme_50k_26.gpx`
  128,857 B, `125 in the lanes.gpx` 18,371 B, `ridge-loop.gpx` 94,093 B).
  These were the USB copies, including a name with spaces.
- **The write:** 685 bytes in 0.79 s, then **DIGEST matched** (size and
  CRC-32 `d7c6c871`). A second listing showed 4 routes.
- **Not measured yet:** speed. The file was too small to show it; 0.79 s is
  mostly round trips. The log showed "0 KB/s" from integer rounding, so
  0.1.2 logs bytes per second instead.

**Reading:** a GPX chosen on the phone lands in Trail's `Routes/` over BLE,
verified, with no folders for the user and no USB. The transport question is
answered.

### Open (phone delivery)

- [x] Jon: run Route Sender's test plan. The core send passed in run 2.
- [ ] Trail shows and loads a route sent this way (check on the watch).
- [ ] A real-sized route (about 100 KB) for speed, and the Share entry from
      another app.
- [ ] Does Trail see a route that arrives while it's running, or only after
      reopening? `Navigator::scan()` runs when the route list is built.
- [ ] Does the UNA app notice or mind another app using FTS on the same link?
      Both apps share one FTS channel and its replies.
- [ ] Transfer speed for a typical route (the log's `Written in` line).
- [ ] UNA's answer to the forum post and the request.
- [ ] Scan with the UNA app force-stopped: does the watch advertise then?
      This only matters for a web-page sender, which is ruled out anyway on iPhone.

---

## SDK v1.6.0 (14 October 2026)

The SDK released v1.6.0 (structured workouts, GPS speed filter, buzzer pitch, shared `:/Workouts`). Our pin is unchanged (`a7a995a1`); ABI 3 / kernel 1.4.0 at both. What it means for this app, and the plan to move the pin, are in `hybridx-race/docs/NOTES.md`, "Amendment — UNA SDK v1.6.0 reviewed" (5.21-5.24).

**Decision (14 October 2026):** take the alert improvements from v1.6; GPX delivery to the watch is still the blocker. See `hybridx-race/docs/NOTES.md` 5.25.

## Run link: Trail leaves its runs for HybridX Run's VO2max (15 October 2026)

Trail's runs count towards the VO2max HybridX Run shows. Trail judges and shows
nothing of it: when a run is saved it writes the run's steady minutes to the
shared folder, and Run counts them the next time it opens. The plan, the
decisions and the other half are in `hybridx-run/docs/VO2_LINK_PLAN.md` and
Run's NOTES (L1, L2, L4).

- **What Trail writes.** One of three files, `../SharedData/HybridX/
  trail_vo2_0.json` to `_2.json` (the empty slot, else the oldest run's), with
  the run's start UTC as its ID, its sustained max HR and up to 120 windows
  (the first two hours): minutes past the 5-minute warm-up with 40+ good
  seconds (Run judges them again with its own 55). Nothing is written for a run
  with no windows and no max HR, or for a discarded run. Format:
  `hybridx-run/Software/Libs/Core/Header/Vo2WindowFile.hpp`.
- **The code is Run's, copied** (`Software/Libs/Vo2Link`, README there): the
  window builder, the file codec and `SafeFile`. CI fails if a copy differs
  (`Utilities/check-vo2-link-copies.sh`, which also `--sync`s from Run).
- **The same speed as Run's.** Run feeds its windows UNA's *corrected* GPS speed
  (`GpsSpeedFilter`, Run R6b: the receiver's raw speed reads 0.7-5.8% low and
  the ACSM cost goes with speed). Trail is on the older RunLVGL base and has
  only `SpeedSmoother`, so it now runs a **second filter, `mVo2Speed`, beside
  the smoother, with Run's geometry (2 / 180 / 2 ticks)**, ticked from the same
  place; only the VO2 feed reads it. **Trail's own pace readout, maxima and FIT
  are unchanged.** This needed three more latches (position fresh, and
  freshness stamps for HR, GPS speed and grade), all for the feed.
- **Where it hooks in.** `startTrack` resets (`startVo2`); each `processTrack`
  tick runs the filter and `feedVo2()` (the same fields, gates and 2.5 s
  freshness as Run's); `stopTrack` on a save calls `saveVo2Windows()`. The
  windows (about 2.4 KB) and the builder are members of `Service`; the 8 KB
  file buffer is allocated once at save and freed.
- **Also computed, not shown:** the run's average grade-adjusted speed (Run's
  NOTES, L4). Trail does not log it yet.

### Run link verified
- Host tests: **149** (5 new), also under ASan + UBSan.
- Watch target compile check (Ubuntu's arm-none-eabi-gcc with the syscall
  stubs, **not for a watch**; the watch copy comes from CI): 452,332 B, no
  warnings outside SDK files. Size against before was not measured. Simulator
  builds.
- Simulator, a 430 s run of `sim-wrong-turn.gpx`, saved: `trail_vo2_0.json`
  written (113 B: run ID, max HR 145, two windows). **That real file was then
  put in Run's simulator, which read it**: 2 windows kept, the run's max HR
  added, no estimate (it takes 5 steady minutes), the mark moved.
- Not verified: anything on a watch; that the corrected speed agrees between
  the two apps on one run (needs a field run: the same route in both); the time
  Run takes to read the files; Trail's RAM on the watch (about 3 KB more, and
  the 8 KB buffer at save).
- Not done: Trail's pace readout still uses the receiver's raw speed (as
  before); moving Trail onto UNA's newer base is a separate, larger job.

## Activity link: Trail tells Streak about each saved run (27 October 2026)

Phase 4 (Trail) of the HybridX activity link (`hybridx-link/docs/ACTIVITY_LINK.md`).
When a run is saved, Trail adds it to `../SharedData/HybridX/act_trail.json`, the file
HybridX Streak reads. On a watch, Streak cannot read other apps' `Activity/` folders
(Streak NOTES, Gate 0), so until now a Trail run never counted towards the streak.
Trail is the file's only writer. Nothing about the run, its laps, its `.fit` or the
`trail_vo2_*` files for Run changes. The slot (`act_trail.json`) was reserved in phase 1,
so the Streak already built reads it: no Streak change is needed.

- **Where**: `Service::writeActivityLink`, called in `stopTrack` right after
  `notifyNewActivity()`, inside `if (mActivityWriter.stop(fitTrack))`. So it runs only
  for a run whose `.fit` closed properly. A discarded run, an empty one, and one
  recovered after a crash (`recoverInterrupted`) write nothing, as in Run and Race.
- **The entry**: the start is the new `mStartUtc`, set in `startTrack` (the start the
  `.fit` is named from), so Streak counts a run once however it finds it. The zone is
  the offset of `mTimeTracker.getLocalTime(mStartUtc)` from UTC. The duration is active
  time, the distance is the active distance, the heart rate is the run's average and
  maximum, and the sport is Run (1), which Streak reads as its Run kind (the FIT sport is
  running). Trail runs and Run runs both count as Run in Streak; its list shows which
  app each came from.
- **The file**: Run's writer with Trail's slot and name. The old file is read with
  Trail's `SafeFile` copy (the primary if it decodes, else its backup), `append` keeps the
  newest 16, and `SafeFile::write` saves it. The two buffers come from the heap. A failure
  is a warning and never affects the save.
- **Code**: `Software/Libs/Link/` is a byte-identical copy of `hybridx-link`'s library
  (change that, then `hybridx-link/Utilities/check-link-copies.sh --sync`; CI checks it).
  `libs.cmake` adds it to the service. Like Run and Race, Trail's own host tests do not
  compile it: `hybridx-link`'s tests cover the library.
- **`sim_run.sh`**: `DISCARD=1` discards the activity instead of saving it.

### Activity link verified
- Host tests: Trail 149 (unchanged), Link 29, Streak 136 (2 new: Trail's real bytes,
  and Run, Race and Trail's real bytes on one watch, found once each), Streak also under
  ASan + UBSan.
- Simulator, `sim-wrong-turn.gpx`:
  - run 1 (71 s) wrote `[1793135061,1440,71,362,145,159,1]`: the same start second as
    the `.fit`'s name (21:04:21 UTC), and its session's timer time (71 s) and distance
    (361.85 m);
  - run 2 added a second entry, oldest first;
  - a run discarded from the action menu (`DISCARD=1`) wrote no `.fit` and left the file
    byte for byte as it was.
  The average heart rate is 145 in the summary and 144 in the FIT: the summary rounds
  the average and the FIT truncates it. Run's summary does the same.
- **The family check** (`hybridx-link/docs/experiments/family_check.sh`): Run, Race and
  Trail recorded at once into one shared folder, then Streak opened twice. All checks
  passed, in quick mode and with 11-minute sessions (`LONG=1`) under Streak's default
  minimum (ACTIVITY_LINK.md, "Family check").
- Watch target compile check (not for a watch; CI builds the real one): 455,260 B, no
  new warnings. The simulator builds.
- Not checked: anything on a watch.

## The Streak line (28 October 2026)

Streak now leaves `../SharedData/HybridX/streak_now.json` each time it saves. After a save, Run,
Race and Trail read it and every app's activity summary, and show "3 of 4 this week" and
"8-week streak" on their Saved screen, worked out by Streak's own rules. The design, its limits
(the streak is left out when only Streak can know it; no line on a treadmill run) and the checks
are in `hybridx-link/docs/ACTIVITY_LINK.md`, "The Streak line". The code is the link library's
`StreakNow` (copied into each app), and `Service::sendStreakLine()` in each app (in Streak,
`Service::saveStreakNow()`).

## App IDs from the portal (9 November 2026)

Jon created the store listings (`hybridx-link/docs/STORE_RELEASE.md`). This app's portal App ID
is now in every place that names it: the watch build's `CMakeLists.txt`, `Resources/app-manifest.json`
and the simulator's `CMakeLists.txt`. X Trail `1C83FDDE4EA3C880` (was `71ABD15ED7526601`). The packager still names the development ID,
only to refuse it on a release. The CHANGELOG says 1.0.0. What is left: the tag `trail-v1.0.0`
(Jon, on GitHub), then the upload.

## T4: the first field test's amendments (24 November 2026)

Jon ran X Trail (the store install) on a real route and asked for five things:

1. a warning when you are on the route but running it the **wrong way**;
2. the off-course warning at **20 m** (it was 50 m: the 1.0.0 store text's "25 m" is the
   distance the arrow back appears, `Navigator::kGuideMinM`, not the alert);
3. the off-course banner hid the map: it was a band across the middle, over the runner's
   arrow (drawn 12 % below centre on a heading-up map) and the route around it. He chose a
   **segment** of the screen, the map visible in the rest; then the **top** segment;
4. after the route was complete, tracking and the timer seemed to stop; it should go on
   until he ends the activity. He confirmed (asked) it was the **map and navigation face**
   that looked frozen;
5. can the app see its own folder name? A store install's folder looks random to a runner,
   who can't tell where GPX files go.

### T4.1 Off course at 20 m

`OffCourse::Config`: off at **20 m** for 5 s (was 50 m), back on within **12 m** for 3 s
(was 30 m; Jon chose 12 m of 10, 12 and 15: 8 m of hysteresis, about one GPS error), and
fixes whose own precision is worse than **20 m** are ignored (was 25 m: such a fix can't
tell 20 m from the line). The 60 s reminder is unchanged. The arrow back now shows from
12 m (`kGuideMinM`), so it is always in the banner while it says off course. The T1.2
walk-through holds with the new numbers (`OffCourseTest.cpp`, rewritten scenario by
scenario), plus two new ones: 25 m off for 5 s now buzzes (under 50 m it never did), and a
path drawn 10-18 m off the GPX never buzzes.

**What 20 m means on the run:** the 5 s confirmation still guards against GPS spikes, so
the buzz comes 5 s after crossing 20 m: about 35 m from the line at 3 m/s on a sharp wrong
turn, less on a gentle one. The simulator's runner is fast (5.5 m/s): "went off (43 m off)"
(it was 61 m at 50 m). Shortening the 5 s is one line, at the cost of spike protection.

### T4.2 Wrong way

**`WrongWay`** (`Core/WrongWay.hpp`), a state machine beside `OffCourse`, judged on the
tracker's progress along the route, not GPS heading (T1: heading from 10 m of running is
useless). **30 m back** from the furthest point reached, held **3 s**: "Wrong way" (about
10 s at running pace, past the ~12 m a fix inside a corner projects back). Reminders every
60 s. **"Right way"** once the runner has gone 20 m forward from the lowest point, held 3 s.
Nothing before the route is joined or after the finish; off course takes over (the wrong
way is dropped quietly); fixes worse than 20 m, or more than 12 m off the line, don't count;
the furthest point starts again after 60 counted fixes without a new one, so GPS drifting
at a feed station (slower than 0.5 m/s) never adds up. The events ride on
`OffCourse::Event` (`WentWrong`, `StillWrong`, `RightWay`), so `NavAlert` carries them;
off course wins a fix that raises both. No turn cues while wrong.

**Found while testing: the tracker followed a short turn backwards.** On an out-and-back
drawn along one path (as planners draw them), a runner who turns before the GPX's end (a
cone placed short, or GPS that falls a few metres short at the turn) is equally near both
legs, and the 2x cost of "behind" put them back down the outward leg: "to go" grew, and the
finish could be lost. New host tests showed it turning 10 m and 25 m short (every seed
failed) and, with 8 m of noise, at the turnaround itself. With a wrong-way warning on top,
every such runner would have been told to turn round. Fixed in `RouteTracker`:

- once the match is **20 m behind** the furthest point reached, the tracker looks ahead of
  that point (in its window) for a leg that passes the runner (within 20 m) running the
  **opposite way** to the leg they are on, at least as far beyond the furthest point as they
  are behind it: the same place, on the way back. Held **3 fixes**, it is taken (a jump).
  The direction test is the route's own geometry, so on a point-to-point route the nearest
  point ahead (same leg, pointing the other way) is never taken, and a genuine wrong-way
  run is followed back;
- guards: 20 m is more than 8 m of noise either way can fake; the 20 m must come within 30
  fixes of the furthest point (which starts again after 30 fixes without a new one, so a
  rest at the cone is judged from the rest); and while a way back exists but is not yet
  taken, `Position::wayBack` holds the wrong-way count off;
- `Position::jumped` marks a match that was a jump (rejoin, shortcut, turnaround); the
  wrong-way count starts again from the new place (still wrong, if it was: a loop run
  backwards is warned once, not at every lap's start).

A first try with 10 m and no guards snapped runners onto the return leg on the way out
(8 m of noise, errors of 200-590 m): the guards are what make it safe.

**Known limits:** at the turnaround itself, "to go" can be ~50 m out for a few seconds
before the return leg is taken. On a same-path lollipop, turning back early on the stick is
read as being on the way home (the GPX can't tell the two apart). A runner who chooses to
run a route backwards is warned and reminded every minute: a "reverse route" option is the
brief's P1 feature.

**Buzzes** (`Service::notifyNav`): wrong way is quick and insistent, not off course's two
long ones: 4 x 120 ms beeps and 3 x `STRONG_BUZZ_100`; still wrong, 2 and 2; right way as
back on course (two short beeps, a double click).

### T4.3 The banner: a cap across the top

The banner is now a cap over the top of the face, 82 px deep and square-cornered (the round
glass cuts it), just clear of the scroll indicator at 9 o'clock, over every face as before.
SemiBold 20 title, Medium 18 detail with the arrow before it, the pair centred. Widths
measured in Poppins (Pillow): the widest title, "Route complete", is 161 px, inside the
circle's 167 px at its row; the widest detail with its arrow ("1888 m from line") 183 of
207. The runner's arrow, the route near them and the scale bar stay visible. The map's own
top lines (to go, the next turn) hide while the cap is up, as it replaces them.
Colours: yellow off course, **orange wrong way** ("Wrong way / turn around", the arrow the
route's own way as the runner faces), green back on course, right way and route complete,
magenta turn cues. The navigation face's status line says "Wrong way" in orange.

**Found while capturing: "Back on course" never showed.** The service sends an alert just
before the status it comes from, and `TrackScreen::onNavAlert` ended by redrawing from the
Model's status, which was still the one before: after "back on course" it still said off
course, so the yellow banner went straight back over the green one, and the next status
hid it. Only the buzz told the runner (T3's capture 23 shows the map without it, too). The
good-news alerts (back on course, right way, the finish) now leave the redraw to the next
status, a moment later.

### T4.4 After the finish

**Nothing stopped.** The service records until the activity is saved (as before); only the
navigation was finished: the tracker holds progress at the route's end, so the map said
"0 m to go" and the navigation face showed Done = the route's length, while a walking
runner barely moves a 300 m map. Now, after the finish: the map's top lines show the
run's **time and distance**, counting (lime); the navigation face's top row is **Time**,
Done is the run's distance, the status "Finished", the foot "R1 to save". Alerts stay off
after the finish (T1.2's rule 6: walking back to the car).

### T4.5 The folder on the route list

- **The platform:** the SDK has no call that names an app's own folder (`ISystem`,
  `IFileSystem`, the kernel messages: none), and the sandbox hides `Apps/` from an app
  (Streak NOTES, Gate 0: listing `..` lands elsewhere, sibling folders are refused).
- **Jon's watch:** the store install is `Apps/1C83FDDE4EA3C880`, **the portal App ID**, which
  the build defines (`APP_ID`, `una-app.cmake:244`). So the app can name it for certain.
- `Service::findAppFolder` (once at start): the App ID; unless `fs.objectInfo("/")` names
  exactly `HybridXTrail` (a development copy over USB), which is then believed. Anything else
  it returns is ignored and logged (`App folder: objectInfo("/") ...`): the simulator says
  "Output" (its root folder). Whether the watch names the folder this way is untried. Sent
  in `RouteList` (`folder[24]`).
- **The route list:** "Add routes" reads "in 1C83FDDE4EA3C880" (Italic 18, 206 px), and R1
  on it opens **Add routes** (`AddRoutesScreen`): "Over USB, copy GPX files into: Apps /
  1C83FDDE4EA3C880 / Routes", and that they show when X Trail next opens (`scan()` runs at
  start).
- **Follow-ups, not done:** Route Sender looks for `/Apps/HybridXTrail` (`RouteFile.java:17`),
  so it would not find a store install: it should try the App ID too. And the request to UNA
  could ask for a call that names the app's folder (`UNA_GPX_REQUEST.md`).


### T4 verified (in the container)

- **Host tests: 172** (149 before; 23 new: `WrongWayTest` 15, the tracker's turnarounds 5,
  `OffCourse` 2 more, `Navigator` 1), also under ASan + UBSan, clean. The "never" cases:
  the straight route, the square loop, the bow tie, switchbacks 20 m apart and the
  out-and-back, each with 0, 3 and 6 m of noise over 5 seeds; the out-and-back with 5 and 8 m
  over 20 seeds; turning 10 m and 25 m short over 10; five minutes standing with 8 m of
  wander; four minutes of 0.4 m/s drift; a rejoin behind after a detour.
- **Watch target** compile check (Ubuntu's arm-none-eabi-gcc with the syscall stubs, not for a
  watch; CI builds the real one): no warnings outside the SDK, `.uapp` 464,368 B. The
  simulator builds with no warnings in Trail's code. `NavUpdate` and `RouteList` stay inside
  the 256-byte message block (static asserts).
- **Simulator:**
  - `sim-reverse.gpx` (`capture_t4.sh`, `sim_run.sh`): "went wrong way" 13-20 s into the run,
    "still wrong way" a minute later, once each lap (not a fresh warning at the loop's start);
  - `sim-wrong-turn.gpx` (`capture_screens.sh`): "went off" at 38-45 m (the simulated runner
    does 5.5 m/s) and "back on" at 0 m, the cap over the map with the arrow back, the runner
    and route visible under it, then the green "Back on course" (capture 23);
  - `sim-3-laps.gpx` run on past the finish (`capture_t4.sh`): the map and navigation face show
    the time and distance counting after "Route complete"; the saved `.fit` has a record every
    second of the 53 s between the finish and the pause, and 1,505 m on the 1,200 m route;
  - the route list's "Add routes" reads "in 1C83FDDE4EA3C880", R1 shows the path; the
    service logs `objectInfo("/")` as "Output" in the simulator, so the App ID is used;
  - LVGL pool peak 82 %, as before.
- `capture_screens.sh` now takes the maps and data faces on the three-lap route (the runner
  stays on it) and the off-course part on the wrong-turn route after a relaunch: the run it
  replaced depended on where the simulated runner happened to be, and its frame 21 (in T3's
  captures too) showed the map after the alert rather than during it.

### For Jon on the watch (T4, second run)

1. **Off course:** on a known loop, a deliberate 20-30 m detour: one buzz about 5 s after you
   pass 20 m, the yellow cap across the top with the arrow back, the map below it; "Back on
   course" once you're within 12 m.
2. **Wrong way:** turn round on the route and run back 50 m: the quick buzz and the orange
   "Wrong way / turn around" within about 15 s, the arrow pointing the route's way; turn again:
   "Right way". Tell me if it ever fires when you are going the right way.
3. **An out-and-back's turnaround:** run to the cone (and once, turn a little before the GPX's
   end): no wrong-way buzz, and "to go" counting down on the way back.
4. **After the finish:** carry on a few minutes: the map shows the time and distance counting;
   the navigation face says Time and Finished; the saved run includes the extra minutes.
5. **The folder:** the route list's "Add routes" should read "in 1C83FDDE4EA3C880" (the store
   install); R1 shows the path. If you also have a USB copy in `Apps/HybridXTrail`, see whether
   that one says "HybridXTrail" (it does only if the watch names the folder: we don't know yet).

## T5: 1.1.0 for the store (24 November 2026)

Jon asked for 1.1.0 to be packaged for the store and his entry to UNA's November app competition.
The steps, the release notes and a draft entry: `docs/SUBMISSION.md`.

- **Previews** (`Resources/previews/`, `store_previews.sh`): six, now with off course on the new
  cap (`21-off-course.png`) and the wrong way (`t4-01-wrong-way.png`, from `capture_t4.sh`); the
  navigation face's preview is dropped to keep six. `--recapture` runs both walkthroughs.
- **Gallery** (`docs/store/`, `hybridx-link/Tools/Brand/store_images.py trail`): the off-course card
  says 20 m, **Wrong way** replaces **Heading up**, the routes card says the watch names the folder;
  the family card now has X Training. Contrast: 72 text blocks, none under 4.5:1.
- **Store text** (`hybridx-link/docs/STORE_RELEASE.md`, "X Trail"): two claims in 1.0.0's text were
  wrong and are corrected: "off by 25 m" (the alert was at 50 m; 25 m was the arrow back), and
  "300 m to 3 km with one button" (the zoom has been nine steps, 60 m to 3.5 km, on UP and DOWN,
  since 28 October).
- **Checked:** built as 1.1.0 (`-DBUILD_VERSION=1.1.0`, the local compile check), then
  `pack-store-zip.sh --expect-version 1.1.0` passed (the portal's manifest rules, both SDK
  validators, the App ID in all three places). That zip was deleted: only CI's, from the tag
  `trail-v1.1.0`, goes to the portal.
- **Not done on a watch:** the whole of T4. The release steps put Jon's short watch test (with the
  tag's own `.uapp`) before the upload.


## Button lock (5 December 2026, Jon's request)

Hold **R2 for 3 seconds** on the live run screen to lock the buttons, and again to unlock.
- `TrackScreen`: R2's press code starts a 3 s LVGL timer, any R2 release cancels it. At 3 s the lock
  toggles (`Model::buttonsLocked`), a cap banner says "Locked, Hold R2 to unlock" or "Unlocked", and the
  bezel's R2 (lap) hint goes while locked. The click that follows the hold is swallowed, so it never
  marks a lap or flips the map.
- While locked every other key is ignored; a press shows "Locked, Hold R2 to unlock" for 1.5 s.
  An off-course or wrong-way banner is never overwritten.
- A short R2 still acts on its click, as before (no delay to laps or the map flip).
- The lock is the Model's, so an alert screen in between does not clear it; `MainScreen::onShow` does.
- **Checked:** the simulator (Xvfb, xdotool): lock, a key ignored, a short R2 ignored, unlock, paging
  works again. **Not done on a watch:** whether the kernel sends the click after a 3 s hold (the code
  eats it either way), and a wet or gloved feel of 3 s. A lock also blocks R1, so a run cannot be
  ended while locked: unlock first.
