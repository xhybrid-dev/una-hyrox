# NOTES — HybridX Race

Running log of findings, decisions, versions and discrepancies.
Newest phase at the bottom. Every claim here cites a file path or pasted
command output; anything unverified is marked **UNVERIFIED**.

---

## Phase 0 — Orientation and environment (21 September 2026)

### 0.1 Status

Phase 0 complete except for **Gate 0**, which cannot be run: Jon has no watch.
Jon's decision: on-watch gates are **deferred, not failed**. Verification moves
to host tests, the PC simulator and FIT decoding; every hardware check is
recorded in `ON_WATCH_TESTS.md` instead of being skipped.

Jon has confirmed the §7.1 station table as correct, so Gate 1 is unblocked.

### 0.2 SDK commit and version

| Item | Value | Evidence |
|---|---|---|
| Commit | `b0f8955e41505486be3b0a8c81af3628584cc4f0` | `git log -1` |
| Date | 2026-09-17 16:30:37 +0100 | `git log -1` |
| `git describe` | `apps-v1.5.0-rc4-3-gb0f8955e` | `git describe --tags` |
| Branch | `main` | — |
| LVGL submodule | `v9.5.0` (`85aa60d1`) | `git submodule status` |
| Kernel ABI | `KERNEL_INTERFACE_VERSION 3` | `Libs/Header/SDK/Interfaces/IKernel.hpp:37` |
| `minKernelVersion` floor | **1.4.0** | `min_kernel_version.py --print` |

**We cannot pick an SDK tag.** `Examples/Apps/RunLVGL` is absent from
`sdk-v1.2.0`, `sdk-v1.3.0` and `sdk-v1.4.0`; LVGL landed on `main` on
2026-09-16, five days after the newest tag:

```
$ for t in sdk-v1.2.0 sdk-v1.3.0 sdk-v1.4.0; do
    git ls-tree -d --name-only $t Examples/Apps/RunLVGL; done   # all empty
$ git log --diff-filter=A --format="%ci %h %s" -1 -- "Examples/Apps/RunLVGL/*"
2026-09-16 10:16:31 +0100 30c535bf feat(runlvgl): PC simulator, ...
```

So the brief's Phase 0 instruction to "list SDK tags and pick the commit
compatible with Jon's kernel" is not achievable while we use LVGL. **We pin the
commit above.** When Jon gets a watch, its kernel version must be checked
against the 1.4.0 floor before anything is installed.

Two commits on `main` after `sdk-v1.4.0` matter to us directly:
- `b3eec0d6 fix(apps): number laps with their own message_index` — before this,
  every lap in a multi-lap file claimed `message_index` 0. We depend on correct
  lap indices, so this fix is required, and it exists only on `main`.
- `35b9a43c fix(apps): end the activity at the pause, not at the save` — trims
  the trailing UI pause out of elapsed time. Relevant to our pause accounting.

### 0.3 Environment verified in this container

| Tool | Version | Note |
|---|---|---|
| CMake | 3.28.3 | SDK needs ≥ 3.21 |
| Ninja | 1.11.1 | simulator uses `-G Ninja` |
| Python | 3.11.15 | + `pyelftools`, `Pillow` (packaging), `fitdecode` (validation) |
| `arm-none-eabi-gcc` | 13.2.1 (Ubuntu `15:13.2.rel1-2`) | **not the supported toolchain — see 0.4** |
| SDL2 | 2.30.0 | simulator |
| Xvfb / ImageMagick / xdotool | — | automated screenshots, see 0.8 |

`UNA_SDK` must be exported; it is not persisted anywhere, so every build command
sets it explicitly.

### 0.4 Toolchain: the distro ARM compiler does NOT work unmodified

`Docs/sdk-setup.md:16` warns that the system `gcc-arm-none-eabi` is "often
incompatible (newlib syscall stubs such as `_write` can be missing)".
**Confirmed exactly, with the predicted symptom:**

```
ld: .../libc.a(libc_a-writer.o): in function `_write_r':
    undefined reference to `_write'
... same for _close, _read, _lseek
collect2: error: ld returned 1 exit status
```

Root cause, traced with `ld -t`: `Libs/Source/AppSystem/linker/Main/Sections.ld`
resolves libc calls to addresses the kernel exports
(`linker/LibC/libc_exports_0.0.3.ld`, `PROVIDE(printf = 0x0802A371)` etc.) and
then `/DISCARD/`s `libc.a`, `libm.a` and `libgcc.a` (`Sections.ld:140-145`).
The kernel exports **no** `_write` / `_close` / `_read` / `_lseek`
(`grep -c` over the exports file returns 0). ST's toolchain does not pull those
newlib reentrant wrappers into the link; Ubuntu's does, despite `-nostdlib`.

**Workaround used here (development only):** four `ENOSYS` stubs compiled
separately and injected via `-DCMAKE_EXE_LINKER_FLAGS=<stubs.o>` at configure
time. No SDK file was touched. The code that would call them is discarded by the
linker script, so they are link-time filler only.

> ⚠️ **This build must not be treated as installable.** It was produced with the
> toolchain the SDK documents as incompatible. Before anything goes on a watch,
> rebuild with **STM32CubeIDE or STM32CubeCLT's `arm-none-eabi-gcc`** and confirm
> the stubs are no longer needed. Recorded as **W1** in `ON_WATCH_TESTS.md`.

Note this is why brief §3.3 lists a `syscalls.cpp` in the app's CMake directory
— see the conflict in 0.6, item 3.

### 0.5 Builds and tests run

**SDK host tests — pass.**
```
$ cmake -S Tests/Host -B build-host -DCMAKE_BUILD_TYPE=Debug && cmake --build build-host
$ ctest --test-dir build-host --output-on-failure
100% tests passed, 0 tests failed out of 1
$ ./build-host/una-sdk-host-tests
[==========] 408 tests from 33 test suites ran. (36 ms total)
[  PASSED  ] 408 tests.
```
GoogleTest is fetched by `FetchContent` from GitHub at pinned commit
`52eb8108` (`Tests/Host/cmake/FetchGoogleTest.cmake`) — the host test build
needs network on first configure. No ARM toolchain required.

**RunLVGL for the watch — builds, with the 0.4 caveat.**
```
$ cmake -G "Unix Makefiles" -S Examples/Apps/RunLVGL/Software/Apps/RunLVGL-CMake \
    -B build-arm3 -DCMAKE_EXE_LINKER_FLAGS=<stubs.o>
$ cmake --build build-arm3 -j4
-> Examples/Apps/RunLVGL/Output/RunLVGL_1.5.0-rc4-3-b0f8955.uapp   (419 740 bytes)
```
Configure log confirms: `APP_ID: A1B8E3F04C7D925E`, `APP_NAME: RunLVGL`,
`DEV_ID: UNA`, `UNA_APP_GUI_RAM_LENGTH: 900K`, `UNA_APP_GUI_STACK_SIZE: 24*1024`,
`UNA_APP_SERVICE_RAM_LENGTH: 500K`, autostart OFF, icons ON.

**RunLVGL simulator — builds and runs.**
```
$ cmake -S .../LVGL-GUI/simulator -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
$ cmake --build build -j4        # [589/589] Linking CXX executable bin/RunLVGLSimulator
$ SDL_VIDEODRIVER=dummy timeout 15 ./RunLVGLSimulator
  LvglPort::init  : LVGL 9.5.0 ready, 240x240, stripe 30 rows
  ScreenManager   : LVGL pool: 18216/35936 B used, peak 50%, frag 1%
  Service::run    : GUI is now running
```
`"GUI is now running"` is the same pass condition the SDK's own
`linux-simulator.yml` uses. Measured LVGL pool peak on the main screen: **50 %
of 35 936 B**. Screenshot of the unmodified app: `docs/screens/phase0-runlvgl-unmodified.png`.

### 0.6 Conflicts between the brief and the SDK

Per brief §0 and CLAUDE.md, the SDK wins. Jon should know about these.

1. **Activity file path.** Brief §10.1 says `activity_YYYYMMDDTHHMMSS.fit` under
   `YYYY/MM/`. The code writes a **single** `YYYYMM/` directory
   (`RunLVGL/.../ActivityWriter.cpp:445-474`), corroborated by
   `Docs/BLE-File-Transfer-Service.md:21`
   (`/Apps/Workout/Activity/202607/activity_...fit`).
   `Docs/FitFiles-Structure.md:686` repeats the brief's wrong form — **the doc is
   wrong, the code is right.** We follow the code.
2. **Linker script.** Brief §11.1 requires renaming it to `${APP_NAME}Service.ld`.
   There is one shared script, `Libs/Source/AppSystem/linker/Main/Sections.ld`,
   applied by `cmake/una-app.cmake` for both processes. **Nothing to rename**;
   drop this checklist item.
3. **`syscalls.cpp`.** Brief §3.3 puts one in `HybridXRace-CMake/`. No
   `syscalls.*` exists anywhere in the SDK and `RunLVGL-CMake/` contains only
   `CMakeLists.txt`. With ST's toolchain it is unnecessary. If we ever have to
   ship with a non-ST toolchain, 0.4's stubs are the shape it would take.
4. **Version tagging.** CLAUDE.md says tag `vX.Y.Z` "so the SDK's version script
   picks them up". `cmake/una-app.cmake:149` hardcodes the tag prefix `apps-`:
   `una-version.sh ${WORKING_DIR} apps-`, which greps `git describe --match
   "apps-v*"`. A `v0.1.0` tag on our repo **will be ignored** and the build falls
   back to `1.0.0`/`1.0.0-dirty`. Two options, both fine:
   - tag `apps-v0.1.0` in our repo, or
   - pass `-DBUILD_VERSION=0.1.0`, which `una-app.cmake:141` honours first.
   **Decision needed from Jon in Phase 5**; defaulting to `-DBUILD_VERSION=`.
5. **Adding FIT enums.** Brief §10.1 says to add missing values to
   `FitProfile.hpp`. That is an SDK file and off-limits. Not a problem:
   `FitWriter::defineMessage` takes raw `{fieldNum, baseType, count}`, so
   `lap_trigger` (field 24, **absent repo-wide**), `wkt_step_name` (field 0,
   absent) and any sport byte go in **our own** profile header.
6. **Companion CBOR activity report.** Brief §10.4 asks us to find where
   Running/RunLVGL produce it. **They don't.** There is no CBOR writer in `Libs`
   at all (`find Libs -iname "*Cbor*"` → nothing; `tinycbor` is vendored but
   unused by any SDK header or app). The app emits only the `.fit`, a
   differently-shaped `.json` sidecar, and a payload-free
   `CommandAppNewActivity`. The report is assembled off-watch from the fetched
   FIT file. **Nothing for us to mirror** — set the manifest `supports*` flags
   honestly and write good laps. Anything more must be checked against the phone
   app, not this SDK. **UNVERIFIED** against the phone app itself.
7. **`CMakePresets.json`** does not exist in the SDK (only LVGL's own, vendored).
   All builds use explicit `-S/-B/-G`.
8. **`Docs/SensorsLayer.md` is stale** — it has no `HEART_RATE_EX` entry, though
   that is the sensor the activity apps use. `Libs/Header/SDK/SensorLayer/SensorTypes.hpp`
   is the truth. Likewise `Docs/Examples/Running-Architecture.md:102` says
   `HEART_RATE` where the code uses `HEART_RATE_EX`.
9. **Two source lists.** Brief §14.11 warns the simulator and ARM source lists
   diverge. **Not true for RunLVGL** — both include the same globbed
   `lvgl-gui.cmake` and `libs.cmake` with `CONFIGURE_DEPENDS`. That hazard is
   TouchGFX-only (`simulator/msvs` vs `simulator/gcc`, policed by
   `msvs-source-sync.yml`). Adding a `.cpp` under `gui/src/` is picked up by both.
   We still build both after every change, per CLAUDE.md.

### 0.7 What the GUI closing does to a running activity (brief §9.4)

**This is the most important finding of Phase 0.**

The kernel does not stop a service when its GUI closes; it sends
`COMMAND_APP_NOTIF_GUI_STOP` (`Docs/service-lifecycle.md` §1.1, §5.3).
RunLVGL handles it like this:

```cpp
// RunLVGL/Software/Libs/Sources/Service.cpp:481-487
void Service::onStopGUI()
{
    mGuiStarted = false;
    requestAccessoryRelease();
    mSensorWristMotion.disconnect();
}
```

It does **not** touch the track. The exit lives in the run loop:

```cpp
// Service.cpp:267-273
} else {
    if (guiInitTimeout.expired()) {      // SDK::Timer, 5 s from service start
        LOG_INFO("No activities, exiting service\n");
        return;                          // Exit app
    }
}
```

`SDK::Timer::expired()` is `const` and does not reset
(`Libs/Header/SDK/Timer/Timer.hpp:127-134`), so once 5 s have passed it is
permanently true. **The exit test has no `mTrackState` term.** Therefore:

| Situation | What actually happens |
|---|---|
| GUI closed while idle | Service exits within ~500 ms. Correct. |
| GUI closed **mid-activity** | Service **also exits within ~500 ms**. `stopTrack()` never runs, the FIT is never finalised, no summary is written, no `CommandAppNewActivity` is sent. The part-written `.fit` keeps its `RecordingMarker` and is repaired only on the **next** app launch by `recoverInterrupted()`. |
| `COMMAND_APP_STOP` (kernel teardown) | Handled properly — `stopTrack(false)` runs first (`Service.cpp:144-152`). |

The shipped app is safe only because its GUI has no route to `exitApp()` during
an activity: `Model::exitApp()` is reachable from `MainScreen`,
`TrackSummaryScreen` and `TrackResultScreen` only, and `TrackScreen` /
`TrackActionScreen` have no idle timeout at all. `Docs/service-lifecycle.md` §5.4
says so explicitly and instructs copiers to add the outstanding-work term
themselves.

**Consequences for HybridX Race (Phase 3):**
- Our exit test must be `!mGuiStarted && guiInitTimeout.expired() && raceNotInProgress()`.
- Brief §8.4's "race, action menu, finished and summary screens never exit on
  idle" must be honoured strictly, because it is load-bearing, not cosmetic.
- Stopwatch (`Examples/Apps/Stopwatch/.../Service.cpp:44-56`) is the example that
  gets this right — it gates its exit on `!mStopwatch.isRunning()`. Copy that
  shape, not Running's.
- **Open question for Jon:** if the GUI is closed mid-race, should the race be
  saved automatically, or should the service stay resident (Stopwatch's choice)
  and let the athlete come back? Defaulting to *stay resident and keep timing*,
  as that matches an athlete accidentally leaving the app mid-race.

### 0.8 Two Phase-3/4 risks retired early

**Batched laps decode correctly — the undo design is safe.**
Brief §10.1 requires laps to be buffered in RAM and written together at `SAVE`,
because a split can be undone. The SDK's `ActivityWriter::addLap()` instead
streams each lap immediately, so that ordering is not exercised anywhere in the
SDK. Proven by experiment: a file with all 16 laps written after every record
and before the session, using the SDK's own `FitWriter`, decoded with the
independent `fitdecode` library:

```
decoded cleanly: 4144 records, 16 laps
last record #4152 < first lap #4153 < session #4169: True
all 16 laps match expected duration/index/dev-fields: True
session num_laps=16 sport=training sub_sport=generic race_format=0 completed=1
```

The three Lap developer fields from brief §10.1 (`segment_type`, `round`,
`station_id`) and the three Session ones (`race_format`, `roxzone_mode`,
`completed`) round-tripped by name, resolved from the `FieldDescription`
messages. Source and decoder kept at `docs/experiments/`; they become `FitOutputTest` in Phase 3.

> Still **UNVERIFIED**: that Strava and Garmin Connect accept it. Only an upload
> proves that — recorded as **W11** in `ON_WATCH_TESTS.md`. `fitdecode` agreeing
> is necessary, not sufficient.

**Automated screenshots are possible.** The simulator has no capture feature and
`LV_USE_SNAPSHOT` is `0` in the SDK's `lv_conf.h` (which we may not edit). The
working route is external: run under `Xvfb`, drive with `xdotool key 1|2|3|4`,
capture with ImageMagick `import -window <id>`. Verified — produced a clean
480x480 PNG of the main wheel (`docs/screens/phase0-runlvgl-unmodified.png`) and
confirmed key injection changes the frame. Phase 4's `docs/screens/` deliverable
needs no human at a keyboard.

### 0.9 Platform facts for later phases

**Buttons** (`Libs/Header/SDK/GUI/Button.hpp`): click codes `L1='1' L2='2'
R1='3' R2='4'`, press `q/w/e/r`, release `a/s/d/f`, chord `L1R2='z'`.
Positions: **L1 top-left, L2 bottom-left, R1 top-right, R2 bottom-right**.
RunLVGL's mapping matches the brief's §8.1 race-screen requirement already:
menus are L1/L2 wheel + R1 select + R2 back; the track screen is L1/L2 face
cycling, R1 → action menu, R2 → lap. Long-press is not a code — screens derive
it from press/release, and RunLVGL's `TrackHoldConfirmScreen` (1500 ms,
`lv_anim`-driven) is the hold-to-confirm pattern to copy. There is **no shared
LVGL hold widget** in the SDK (`SDK/GUI/CountdownTimer.hpp` is TouchGFX-only).

**Simulator keys**: `1..4` = L1, L2, R1, R2; `q/w/e/r` press; `a/s/d/f` release;
`5` raises wrist motion; Esc quits. A key held < 500 ms counts as a click.
Simulated HR ramps 120–180 bpm in "Running" mode and serves `HEART_RATE_EX`.

**Message size cap — 256 bytes.** `Docs/writing-a-clockface.md:310-318`: the
kernel's message pools top out at 256 B; a larger allocation returns `nullptr`
and **the send is dropped silently**. The simulator uses `new[]` and will never
show this. Only Stopwatch guards it with a `static_assert`; Running/RunLVGL do
not. **Every message struct we define gets a `static_assert`.** Our `SUMMARY`
message carrying up to 31 segments cannot fit — RunLVGL passes a raw pointer
into service memory instead (`CustomMessage::Summary`), which works only because
the processes share an address space and is a real lifetime hazard. Phase 3 must
choose deliberately between paging the summary over several messages and
copying RunLVGL's pointer trick.

**GUI custom-message queue is 10 deep** (`SDK/Port/GuiCommandProcessor.hpp:108`)
and drains once per GUI tick. A suspended GUI drains nothing, and once full the
**newest** message is rejected. At 1 Hz that is ~10 s of suspension before loss.

**Heart rate.** `HEART_RATE_EX` (0x43) at 1000 ms. Parser
`SDK::SensorDataParser::HeartRateEx` gives arbitrated `BPM` + `TRUST_LEVEL`,
`SOURCE` (`UNKNOWN/OPTICAL/EXTERNAL`), and raw optical/external pairs. The
brief's FIT gate is confirmed verbatim (`Service.cpp:682-688`):
`bpm > 20 && trust >= 1 && trust <= 3`. Live display is ungated, as the brief says.
An external strap is opt-in via `Accessory::RequestPrepare` with
`kinds = Accessory::Kind::HRM`, sent at GUI start and released on GUI stop.

**Haptics and backlight** are messages, not helpers — `SDK::Kernel` exposes only
`sys, log, mem, comm, fs`. `RequestBuzzerPlay` allows **max 10 notes, so max 5
beeps**; `RequestVibroPlay` allows **max 8 notes, so max 4 effects**, from a named
`Effect` enum (`STRONG_CLICK_100=1`, `ALERT_750MS_100=15`, …). Brief §8.3's
patterns (1 / 2 / 1 short / 1 long pulse) all fit.

**Backlight during a race**: `WristTiltDetector` is **app-local**, copied into
the app (`RunLVGL/Software/Libs/{Header,Sources}/WristTiltDetector.*`), fed from
`FUSION_RAW` at 100 Hz in 10-sample batches. It holds a `float[1024]` window
(~4 KB) — real memory against the service's budget. Outside a race,
`WRIST_MOTION` is used, and its `isDataValid()` *is* the event.

**AppConfig**: RunLVGL does **not** use `SDK::AppConfig` at all — it keeps
settings in its own `settings.json` via `SettingsSerializer`. The only worked
example is `Docs/Tutorials/Waypoint`. Take the pattern from there: constexpr
`Field` table in one file, one entry per line (that is the form
`validate_app_config.py --check-bounds` parses), read in `run()` and not the
constructor, values file capped at **8192 bytes**, at most **32 fields**.

**Packaging**: icons are validated by `app_merging.py` — `icon_60x60.png` and
`icon_30x30.png`, exactly those sizes, square, converted to ABGR2222; required
for every non-Glance app. `APP_ID` is the first 16 hex chars of `md5(app_name)`,
uppercased (`Docs/sdk-setup.md:314-319`), and **must be mirrored into the
simulator's `target_compile_definitions`** or the simulator writes a different
`developer_data_id`. Manifest validation covers only `manifest_version`,
`configFile`, `configFields` and `minKernelVersion`; the `supports*` flags are
not machine-checked by anything in this repo.

### 0.10 Template strategy — refined

The brief assumes a single template. The evidence says split it:

| Part | Source | Why |
|---|---|---|
| GUI, scaffold, CMake, simulator | `Examples/Apps/RunLVGL` | the only LVGL app |
| `ActivityWriter` | `Examples/Apps/Workout` | already non-GPS, distance-free, manual-lap, `Sport::Generic`; its `RecordData` has only HR + battery flags and its `LapData` has no distance or speed |
| Workout-step tagging (F16) | RunLVGL's `addWorkout()` + `wktStepIndex` | `Lap::WktStepIndex` (field 71) exists and is written today |

Starting the writer from Running's copy would mean deleting GPS, speed, altitude
and cadence that Workout never had. Note `RunLVGL/Software/Libs` and
`Running/Software/Libs` are **byte-identical** (`diff -rq` is silent) — RunLVGL
is Running with an LVGL GUI.

**F16 (segment names in Garmin Connect) is more feasible than the brief assumed.**
The workout/workout_step plumbing and the `lap.wkt_step_index` linkage are all
present and exercised by RunLVGL's intervals mode. Only the per-step *name*
(`wkt_step_name`, field 0) is missing from the SDK's profile constants, and we
can define it ourselves. Still P1 — report before implementing.

### 0.11 §11 compliance checklist (started)

- [x] App builds outside the SDK — confirmed: `cmake/una-app.cmake` resolves
      everything through `$ENV{UNA_SDK}` and explicit path variables.
- [x] `minKernelVersion` floor determined: **1.4.0** (ABI 3).
- [x] Icons requirement understood (60x60 + 30x30, square, mandatory).
- [x] `APP_ID` generation method understood; must **not** reuse RunLVGL's
      `A1B8E3F04C7D925E`.
- [ ] `CMakeLists.txt` variables set for HybridXRace — Phase 2.
- [ ] ~~Linker script renamed~~ — **not applicable**, see 0.6 item 2.
- [ ] Memory: start from RunLVGL's 900K GUI RAM / 24 KB GUI stack; measured pool
      peak so far is 50 % of 35 936 B on the main screen. Re-measure in Phase 4.
- [ ] Versioning — see 0.6 item 4, decision pending.
- [ ] `.uapp` in `Output/` for our app — Phase 2.
- [ ] Manifest validates with `--check-bounds` — Phase 5.

### 0.12 Decisions outstanding

| ID | Decision | Needed by | Current default |
|---|---|---|---|
| ~~D1~~ | ~~App name; whether "HYROX" may appear~~ | ~~Phase 5~~ | **Icon decided 23 September 2026: Jon's X mark, white knockout on transparent** — see 5.19. App name/HYROX wording unchanged: "HybridX Race", no HYROX in name or icon |
| ~~D2~~ | ~~FIT sport / sub_sport~~ | ~~Phase 3~~ | **Decided 23 September 2026: `Running(1)` / `Generic(0)`** — see 5.12 |
| D5 | Publishing route | Phase 6 | build for either |
| D6 | Pacing share table | F14 | feature stays hidden |
| — | Version tagging mechanism (0.6 item 4) | Phase 5 | `-DBUILD_VERSION=` |
| — | Mid-race GUI close behaviour (0.7) | Phase 3 | stay resident, keep timing |

---

## Phase 1 — RaceModel core (21 September 2026)

### 1.1 Status

Complete. `RaceData.hpp`, `RaceModel.hpp/.cpp` and four host suites, **66 tests,
all passing**, no warnings under `-Wall -Wextra -Wpedantic`. Gate 1 met.

### 1.2 Decisions taken

**Time is passed in, not read from an injected clock.** CLAUDE.md says "pure C++
with an injected clock"; the brief's own §7.3 event table already passes `t` into
every event, and §7.4 requires the split to be stamped at the button press in the
GUI. A model that called its own clock would re-time every split by up to one GUI
tick (100 ms), which is exactly the bias §7.4 exists to prevent. The SDK's own
pure-logic example takes the same shape
(`Examples/Apps/Stopwatch/Software/Libs/Header/Stopwatch.hpp`: `elapsed(state, nowMs)`).
Jon chose timestamps-as-parameters. **CLAUDE.md's wording should be amended.**

**Mid-race GUI close: stay resident, then autosave after 5 minutes.** Jon's
instinct was straight autosave — an athlete leaving the app has probably
finished. The counter-argument that changed it: R2 is Back/exit almost everywhere
else in the UI and the launcher button is top right, so the person most likely to
leave the app mid-race is the one fumbling for the split button with sweaty hands
at 180 bpm. Straight autosave would end their race irrecoverably on one bad press,
against design principle 2 ("mistakes are recoverable") and F5. The costs are
lopsided: autosaving wrongly bins a 40-minute simulation; staying resident wrongly
costs battery and a leaked service, which is recoverable. So: keep timing, and
autosave + exit if the GUI does not return within **5 minutes**. Implemented in
Phase 3; the window is one constant, and T13 is the chance to tune it.

### 1.3 A bug the tests caught

`LapAccumulatorTest.UndoFinishMergesTheFinalSegmentToo` failed on first run with
a doubled heart-rate sum. Cause: `split()` banks the open segment and, on the
**finishing** split, never opens another — so the per-segment accumulators were
left populated. A later `undoFinish()` then merged that segment's heart rate and
paused time in a second time. Fixed by clearing the accumulators in
`closeCurrent()` (where the banking happens) rather than in `openSegment()`.

Worth recording because it is invisible on every path except undo-after-finish,
which is precisely test T7 on the watch.

### 1.4 Measured

| Item | Value |
|---|---|
| `sizeof(SegmentDesc)` | 3 bytes |
| `sizeof(SegmentResult)` | 24 bytes |
| `sizeof(RaceModel)` | **888 bytes** |
| 31 results | 744 bytes |
| ARM object (`cortex-m33`, `-Os`) | 1511 text, 64 data, 0 bss |

`RaceModel` is comfortable against the service's 500K budget. The 744-byte
segment list confirms 0.9's warning: **the summary cannot travel in one kernel
message** (256-byte pool cap). Phase 3 must page it or use RunLVGL's
pointer-passing trick deliberately.

### 1.5 Deviations from the brief, and why

- **`UNDO_SPLIT` is refused while paused.** Brief §7.3 lists it from `RUNNING`
  only, and the tests assert that. Our action menu does not auto-pause (§8.1 says
  the race clock keeps running when it opens), so this should never bite in
  practice. If T5 on the watch says otherwise it is a one-line change.
- **Heart-rate samples taken while paused are dropped.** Not specified. A pause is
  rest, and counting it would drag the segment average down and misreport the
  effort. `LapAccumulatorTest.SamplesTakenWhilePausedAreDropped` pins it.
- **The lockout also guards the race start.** `START` seeds the lockout reference,
  so a double press on "Start race" cannot split straight out of segment 0. Falls
  out of §7.3's "t − lastSplitTime" with `lastSplitTime` initialised to the start.

### 1.6 Test coverage

| Suite | Tests | Covers |
|---|---|---|
| `RaceTemplateTest` | 14 | §7.2 counts, ordering, half-race round numbering, every station label, buffer bounds |
| `RaceStateTest` | 22 | every §7.3 transition, and the illegal ones |
| `RaceTimingTest` | 18 | §7.5 invariants 1-7 by name, clock wrap, lockout boundary, pause accounting |
| `LapAccumulatorTest` | 12 | heart-rate merge on undo, average-of-averages trap, paused-sample handling |

All seven §7.5 invariants have a test named after them, so a failure says which
promise to the athlete broke. The 90-minute race in
`RaceTimingTest.AFullRaceOfNinetyMinutesAddsUp` runs in under a millisecond.

### 1.7 Not done in this phase

No `Software/Apps/` tree, no messages, sensors, FIT or GUI — those are Phases 2
and 3. CLAUDE.md's "build the watch target and the simulator after every change"
had nothing to build here, but `RaceModel.cpp` was cross-compiled for
`cortex-m33` with the app's real flags to prove it is embedded-clean.

---

## Phase 2 — App scaffold (21 September 2026)

### 2.1 Status

Complete. RunLVGL copied into `hybridx-race/`, renamed throughout, and building
for **both** targets with its behaviour unchanged under the new name. Gate 2's
watch install is deferred (`ON_WATCH_TESTS.md` W3); everything testable here is
verified.

### 2.2 What was copied and renamed

| From (SDK, read-only) | To | Note |
|---|---|---|
| `RunLVGL/Software/Apps/LVGL-GUI/` | `Software/Apps/LVGL-GUI/` | GUI, assets, simulator |
| `RunLVGL/Software/Libs/` | `Software/Libs/` | service, merged alongside our `RaceModel` |
| `RunLVGL/Software/Apps/RunLVGL-CMake/` | `Software/Apps/HybridXRace-CMake/` | renamed directory |
| `RunLVGL/Resources/*.png` | `Resources/` | **replaced**, see 2.4 |

Identity now:

```
APP_NAME       HybridXRace          (no spaces, drives file names)
APP_USER_NAME  HybridX Race         (what the watch shows)
APP_FILE_NAME  HybridXRace
APP_TYPE       Activity
DEV_ID         HybridX
APP_ID         8C345EF26E3350E7     (development only, see 2.3)
```

The simulator's own `target_compile_definitions` carry the same `APP_ID`, because
`Docs/writing-a-clockface.md:80` warns that a mismatch makes the simulator write
a different `developer_data_id` into the FIT file than the watch does.

`RUNLVGL_FRAME_STATS` became `HYBRIDXRACE_FRAME_STATS`; the underlying SDK define
`UNA_LVGL_FRAME_STATS` is the SDK's and was left alone.

### 2.3 APP_ID

`8C345EF26E3350E7` = first 16 hex of `md5("HybridXRace")`, uppercased, per
`Docs/sdk-setup.md:314-319`. **Deliberately not RunLVGL's `A1B8E3F04C7D925E`.**
Before publishing, this must be replaced by the ID the portal issues (brief
§11.1) in *both* `HybridXRace-CMake/CMakeLists.txt` and the simulator's
`CMakeLists.txt`.

### 2.4 Icons replaced rather than reused

RunLVGL's icons were copied in and then **replaced with plain "HX" placeholders**
(teal, white text). Shipping UNA's artwork under our own app would sit badly with
brief §11.6 ("do not use the UNA name or logo"), and the MIT licence grants no
trademark rights. They are placeholders until Jon supplies HybridX artwork (D1).

`app_merging.py` validates them: exactly 60x60 and 30x30, square, converted to
ABGR2222. Build log confirms both were accepted.

### 2.5 Version number confirms the Phase 0 finding

The configure log reads `Detected BUILD_VERSION: 0.0.0-dev`. That is 0.6 item 4
observed live: `cmake/una-app.cmake:149` greps `apps-v*` tags, our repo has none,
so the fallback applies. Harmless now; **must be settled before Phase 5** by
tagging `apps-v0.1.0` or passing `-DBUILD_VERSION=0.1.0`.

### 2.6 Verification

```
$ cmake -G "Unix Makefiles" -S hybridx-race/Software/Apps/HybridXRace-CMake \
    -B hybridx-race/build -DCMAKE_EXE_LINKER_FLAGS=<stubs.o>
$ cmake --build hybridx-race/build -j4
-> hybridx-race/Output/HybridXRace_0.0.0-dev.uapp   (419 732 bytes)

$ cmake -S .../LVGL-GUI/simulator -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
$ cmake --build build -j4
-> build/bin/HybridXRaceSimulator

$ SDL_VIDEODRIVER=dummy timeout 12 ./HybridXRaceSimulator
  LvglPort::init  : LVGL 9.5.0 ready, 240x240, stripe 30 rows
  ScreenManager   : LVGL pool: 18216/35936 B used, peak 50%, frag 1%
  Service::run    : GUI is now running

$ ./hybridx-race/build-tests/hybridx-race-host-tests
  [  PASSED  ] 66 tests.
```

Screenshot under the new name: `docs/screens/phase2-renamed-scaffold.png` —
the wheel reads **HYBRIDX RACE** with RunLVGL's Start/Intervals menu intact,
which is exactly what "behaviour unchanged under the new name" should look like.

The `.uapp` is 8 bytes smaller than RunLVGL's, consistent with a pure rename.

### 2.7 Worth knowing for Phase 3

`Software/Libs/libs.cmake` globs `Sources/*.cpp`, so **`RaceModel.cpp` is already
compiled into both the service and the simulator** — it just is not called yet.
That is free proof it builds in the real app context, ARM included, and it is why
Phase 3 can wire it in without touching the build.

Still inherited from RunLVGL and due for removal in Phase 3: GPS connections and
map building, distance and time auto-laps, the interval phase machine and its
settings and screens.

---

## Phase 3 — Service and GUI integration (21 September 2026)

### 3.1 Status

Complete. Both builds green, 66 host tests pass, and **Gate 3 is met**: a full
16-segment race driven in the simulator produces a FIT file that decodes with
the right laps. Gate 4's on-watch tests stay deferred (`ON_WATCH_TESTS.md`).

Done in two commits because the tree was red in between: the service changes
the message set out from under the GUI, so there is no ordering that keeps both
ends compiling. Part 1 was the service, part 2 the GUI.

### 3.2 Gate 3 evidence

A scripted race — Xvfb, `xdotool` for the buttons, 16 splits four seconds apart
— then decoded with `fitdecode`:

```
decoded cleanly: 67 records, 16 laps
ordering last-record 80 < first-lap 81 < session 97: True

  lap  0  RUN      r1                         6.0s
  lap  1  STATION  r1 SkiErg                  4.0s
  ...
  lap 15  STATION  r8 Wall Balls              4.0s

session: laps=16 sport=training sub=generic format=0 roxzone=0 completed=1 timer=67.0s
message_index sequential 0..15: True
```

Station names in that listing are resolved *from the developer fields*, not from
anything the decoder knows about HYROX — which is the point of §10.1. The
batched-lap ordering Phase 0 proved in isolation now holds in the real app.

Service log for the same run:
```
Service::startRace  : Race started: format 0, roxzone 0, 16 segments
Service::finishRace : Race finished: 16 of 16 segments, completed 1
Service::saveRace   : Race saved: 16 laps
```

### 3.3 The middle dot does not exist in the fonts

Brief §7.2 writes labels as `RUN 3/8 · 1 km`. The first simulator run rendered
that as **`RUN 1/8 □ 1 km`** — an empty box. The shipped Poppins subsets are
ASCII only (`ASCII = "0x20-0x7E"` in `LVGL-GUI/assets/gen_assets.py`), so
U+00B7 has no glyph.

Changed to a hyphen: `RUN 3/8 - 1 km`, `SLED PULL - 50 m`. One constant,
`Race::kLabelSep` in `RaceData.hpp`.

To restore the real middle dot, add `0xB7` to the font ranges and regenerate
with `lv_font_conv` (`Utilities/Scripts/lvgl_assets/lvgl_assets.py`, pinned
1.5.3). That is a Node toolchain and an asset job rather than a code change, so
it belongs with Phase 4's visual pass. **Open for Jon:** hyphen, restored middle
dot, or something else.

This is a good argument for the screenshot pipeline existing: the bug is
invisible in the source and obvious on screen.

### 3.4 Design decisions worth knowing

**The action menu does not pause the race.** RunLVGL's equivalent calls
`trackPause()` in `onShow()`. Brief §8.1 is explicit that the race clock keeps
running when the menu opens, and an athlete who opens it to look would otherwise
have their race silently paused. Ours leaves the clock alone; Pause is an item
in the menu.

**The summary is paged, and the GUI owns its copy.** `SUMMARY_META` resets the
accumulator, then `SUMMARY_PAGE` messages fill it eight segments at a time.
RunLVGL instead sends a raw pointer into service memory
(`CustomMessage::Summary`), which works only because the two processes share an
address space and leaves the GUI holding a lifetime it does not control.

**`label()` is inline in the header.** Both processes need it — the service for
the summary, the GUI for every screen — and the GUI ELF does not link
`RaceModel.cpp`. Found by a linker error, fixed in the right place rather than
by adding the source to the GUI build.

**Screens deleted rather than adapted**: the interval and alert screens
(`MenuIntervals*`, `MenuAlerts*`, `TrackIntervals*`, `IntervalsPicker`,
`AlertSaved`) and the `IntervalsTimer`, `TwoTonePicker` and `Map` widgets. Pace
and distance formatters went with them: a race has neither.

### 3.5 Measured

| Item | Value |
|---|---|
| `.uapp` | 365 428 bytes (RunLVGL was 419 740) |
| `RaceDataUpd` | 72 bytes |
| `SummaryPage` | 140 bytes, 8 segments |
| `SummaryMeta` | 64 bytes |
| `SettingsUpd` | 52 bytes |
| LVGL pool peak | 50 % of 35 936 B -- **superseded, see 5.6**: this was the first screen switch only, and the real peak across the flow is 91 % |

Every message is `static_assert`ed against the 256-byte pool at compile time.
The app is ~54 KB smaller than RunLVGL, consistent with dropping GPS, the map,
the interval machine and nine screens.

### 3.6 Layout issues for Phase 4's visual pass

Phase 3's screens are functional, not designed — that is Phase 4's job. Two
things the screenshots already show:

- On the race screen the "Next:" line runs underneath the heart-rate zone arc.
  Both are at the bottom of a 240 px circle and neither was placed with the
  other in mind.
- The status face is a bare clock and battery percentage; brief §8.2 says to
  reuse RunLVGL's status face, which has proper widgets.

### 3.7 Still to do

- **F14 target pacing and F15 splits face** — P1, and F14 needs Jon's data (D6).
- **F16 workout-step names** — P1; the plumbing exists (`NOTES.md` 0.10).
- **D2 sport/sub-sport**: currently `training`/`generic`. `ActivityWriter::TrackData`
  carries `sport` and `subSport` as parameters, so candidate files are a
  one-line change when Jon wants to compare them on Strava and Garmin.
- The **splits face** on the race screen: only Main and Status exist today.

---

## Phase 4 — Visual pass (21 September 2026)

### 4.1 Status

Done in this container: every screen in brief §8.2 laid out against the round
display's real geometry, the §8.4 idle and suspend rules audited screen by
screen, and the whole flow captured to `docs/screens/`. Not done: looking at any
of it on a watch. Gate 4 needs Jon's eye on the screenshots and T1-T8 on
hardware (`ON_WATCH_TESTS.md`).

Host tests 71 pass at the time of writing (73 after 5.9). Watch target and simulator both build clean.

### 4.2 The middle dot, properly fixed

`NOTES.md` 3.3 recorded that U+00B7 was missing from the fonts and that the
labels had fallen back to a hyphen. Node v22 turned out to be available in the
container, so the subsets were regenerated rather than worked around:

- `assets/gen_assets.py`: `ASCII = "0x20-0x7E,0xB7"`, and `SDK_ROOT` now comes
  from `$UNA_SDK` instead of counting seven directories up from the script —
  out of tree that arithmetic landed on `/home` and the script found nothing.
- Eleven text faces regenerated with `npx lv_font_conv@1.5.3`, 2 bpp,
  uncompressed, matching the flags the SDK's own script uses.
- `Race::kLabelSep` is back to `"\xC2\xB7"` and `RaceTemplateTest` asserts the
  labels byte for byte.

### 4.3 What a round 240 px display actually allows

This is the finding that drove most of Phase 4, and it is worth writing down
because nothing in the SDK docs says it: **the usable width is a chord, not
240 px**, and it collapses fast towards the bottom of the screen.

The display is a 240 px circle centred at (120, 120), so at height y the usable
width is `2 * sqrt(120^2 - (y - 120)^2)`:

| y | Usable width |
|---|---|
| 44 | 186 px |
| 60 | 208 px |
| 100 | 237 px |
| 120 | 240 px |
| 160 | 226 px |
| 180 | 208 px |
| 200 | 179 px |
| 210 | 159 px |

What binds a line of text is its **lowest** pixel, not its baseline: a label at
y = 180 in an 18 px face is still inside 208 px, but its descenders are down at
y = 198 where only 182 px are left. Laying out to the top of a line is how the
heart rate ended up under the arc.

An earlier version of this table was wrong at both ends -- 226 px at y = 60 and
222 px at y = 160, which are each other's values, near enough. The layout was
done against the screenshots rather than the table, so nothing shipped wrong,
but the table is design guidance for later work and is now computed rather than
eyeballed.

Three things were overrunning it, all invisible until the screenshots were
looked at properly:

- **The race screen's segment label.** `BURPEE BROAD JUMPS \xC2\xB7 80 m` is 25
  characters and ran off both sides. The race face now splits it: the name takes
  the accent colour on one line, the work joins the segment counter on the grey
  line below (`1000 m \xC2\xB7 2 of 16`). `RaceModel::label()` is unchanged and is
  still what the FIT lap names and the summary use.
- **The summary's HR row.** `HR 146 avg 156 max` was clipped at both ends. It is
  now two rows, `Avg HR` and `Max HR`, in a proper two-column table inset to
  x = 34..206 — the width the display still has at the bottom row.
- **The heart rate above the zone arc.** The arc is the bottom of a circle of
  radius 113 centred below the screen; its topmost pixel is at y = 185. The
  heart rate was at y = 166 and the arc painted over the bottom of the digits.

### 4.4 Station short names — Jon to sign off at Gate 4

The summary's split rows sit where the display is at its narrowest, and a full
station name plus a time does not fit in 178 px at any face we have. So
`Station` gained a third field, `brief`, used **only** on that row:

| Station | Split row |
|---|---|
| SKIERG | SKIERG |
| SLED PUSH | SLED PUSH |
| SLED PULL | SLED PULL |
| BURPEE BROAD JUMPS | **BURPEES** |
| ROW | ROW |
| FARMERS CARRY | **CARRY** |
| SANDBAG LUNGES | **LUNGES** |
| WALL BALLS | WALL BALLS |

These three abbreviations are display text I chose, not HYROX terminology.
**Jon: say if you would write any of them differently** — it is a one-line edit
in `RaceData.hpp`, and `RaceTemplateTest` pins the width budget
(`kMaxBriefLen`) so a longer replacement fails the build rather than clipping on
the watch.

### 4.5 Three bugs the visual pass found

- **The split list showed no names at all.** `TrackSummaryScreen::redraw()`
  formatted the label into a local and then printed only the index and the time.
  The compiler had nothing to warn about: the variable was written, just never
  read.
- **The start screen still asked "Start before signal acquired?"** — RunLVGL's
  GPS gate, inherited whole, on an app that brief §8.2 says has no GPS gating at
  all. It is now an "On your marks" screen that states the format, the segment
  count and whether Roxzone is split, which is what an athlete on the line wants
  to confirm.
- **The split toast showed the work as well as the name.** Brief §8.2 item 4
  writes the toast as `SkiErg 4:12`; it now uses the name alone.

### 4.6 Idle and suspend, screen by screen (§8.4)

| Screen | On idle | Correct because |
|---|---|---|
| Main menu | Exits the app | §8.4, every menu screen |
| Settings | Saves, then exits the app | §8.4; losing an edit to a timeout would be worse |
| On your marks | **Nothing** | Where an athlete waits for the gun |
| Race | Nothing (no timer running) | §8.4 |
| Split toast | Nothing; its own 2 s timer dismisses it | §8.2 item 4 |
| Action menu | Back to the race after 10 s | §8.2 item 5, never out of the app |
| Hold-confirm | Cancels the hold | §8.4 third bullet |
| Finished | Auto-saves after 60 s | Decision D4 |
| Saved / Discarded | Nothing | Nothing left to lose |
| Summary | Nothing | A race may still be unsaved behind it |

The base `onIdleTimeout()` is empty, so a screen that wants no timeout simply
does not override it — the safe default is the do-nothing one, which is the
opposite of RunLVGL, where ten menu screens got the do-nothing behaviour by
accident.

One change of mind since Phase 3: `MainScreen` used to exempt the `Start race`
row from the idle exit, so that a hesitating athlete was not thrown out. That
re-created exactly the gap §8.4 names, and it exempted the menu's *default*
selection, so in practice the main screen never timed out at all. The exemption
is gone; the "On your marks" screen is the place to wait instead.

Suspend during a hold-to-confirm was already handled —
`TrackHoldConfirmScreen::onSuspend()` calls `cancel()` — and is unchanged.

### 4.7 Screens captured

`docs/screens/phase4-*.png` are straight captures of the simulator driven by a
scripted key sequence (`Xvfb` + `xdotool` + ImageMagick `import`, the rig built
in Phase 0). They are 480x480 because the simulator draws at 2x; the watch is
240x240.

Twenty-one screens, the whole flow end to end: the main menu on each row
(01-04, 07), Settings (05-06), "On your marks" (08), the race face running and
on a station (09, 11), the split toast (10), every action-menu row (12-14, 20),
the finished screen after a complete race and after ending early (15, 21),
Saved (16), and the summary overview and both split pages (17-19).

Two of these are worth looking at side by side. `phase4-15-finished.png` offers
`R1 Save` and `L2 Undo`; `phase4-21-finished-early.png` offers only `R1 Save`,
because brief §7.3 refuses `UNDO_FINISH` on a race that was ended early rather
than finished by a split. Phase 3 advertised the Undo in both.

`phase4-03-main-lastrace.png` shows `Last race` greyed with no R1 hint. Brief
§8.2 item 1 says the row appears "only if a summary exists"; greying it rather
than hiding it keeps the menu the same length every launch and tells a new user
the feature is there. `MainScreen::confirm()` makes it genuinely inert, not just
grey.

The colours are the ones the watch will show: the simulator applies the same
2-bit-per-channel quantisation, which is why the accent colours were picked for
separation rather than subtlety.

The capture rig itself needed hardening. Two runs overlapped on display `:97`,
one killed the other's `Xvfb`, and the surviving simulator kept writing 166-byte
blank frames while its log filled with `Queue is full` — a lost display looks
exactly like a working one if you only check the exit code. `shot.sh` now aborts
when no window is found and warns on any capture under 500 bytes.

### 4.8 Still to do

- **Gate 4 is not met in this container.** Jon reviews the screenshots and runs
  T1-T8; the font glyph, the short names and the arm's-length readability of the
  race face all need a real screen.
- **Splits face (P1)** — the race screen still has Main and Status only.
- **F14 target pacing** still waits on Jon's data (D6).

---

## Phase 5 — Packaging and documentation (22 September 2026)

### 5.1 Status

Gate 5 is **met in full in this container**: the manifest validates, the C++
field table and the manifest agree under `--check-bounds`, and the zip matches
the layout `Docs/deploy.md` specifies. None of it needed a watch.

Host tests 71 pass at the time of writing (73 after 5.9); the watch target and the simulator both build clean.

### 5.2 §11 compliance checklist, completed

Replaces the half-ticked list in 0.11. Every line has its evidence.

**§11.1 Project and build**

- [x] **App lives outside the SDK.** `Software/Apps/HybridXRace-CMake/CMakeLists.txt`
      resolves everything through `$ENV{UNA_SDK}` and explicit path variables;
      no SDK file is modified.
- [x] **`CMakeLists.txt` variables.** `APP_NAME=HybridXRace`,
      `APP_ID=8C345EF26E3350E7`, `DEV_ID=HybridX`, `APP_TYPE=Activity`,
      `APP_AUTOSTART` off, and the four path variables.
- [x] ~~**Linker script renamed**~~ — not applicable; see 0.6 item 2. The SDK's
      `una-app.cmake` generates the service linker script from `APP_NAME`, so
      there is no file to rename.
- [x] **`APP_ID` is ours, not RunLVGL's.** RunLVGL is `A1B8E3F04C7D925E`; ours is
      `8C345EF26E3350E7`, generated locally by the SDK's documented md5 method.
      It is a **development** ID and must be replaced by the portal's before
      publishing — said again in `README.md` and printed by the packaging script
      on every run.
- [x] **Memory**, measured on this build (5.3).
- [x] **Versioning** resolved (5.4).
- [x] **Icons** present: `Resources/icon_30x30.png` and `icon_60x60.png`.
      Placeholders, decision D1 open.
- [x] **`.uapp` in `Output/`**: `HybridXRace_0.0.0-dev.uapp`, 367 476 bytes.

**§11.2 Manifest**

- [x] **Written** at `Resources/app-manifest.json`. Deviation: brief §11.2 puts
      it at `Output/app-manifest.json`, but the root `.gitignore` excludes
      `hybridx-race/Output/` wholesale, so nothing there can be reviewed in git.
      The tracked source of truth is in `Resources/`; `pack-store-zip.sh` emits
      the stamped copy into `Output/Release/`.
- [x] **`minKernelVersion` derived, not typed**: `min_kernel_version.py --stamp`
      then `--check` give `1.4.0` from ABI 3.
- [x] **Field table matches** (`--check-bounds`):
      `4 configuration field(s) OK, field table matches (4 entries)`.

**§11.3 Store package**

- [x] **Zip built and structure verified.** `Utilities/pack-store-zip.sh`
      produces `Output/HybridXRace-<version>.zip` containing the `.uapp`,
      `app-manifest.json`, `icon.png` and `previews/` with six screenshots --
      the content list `Docs/deploy.md` gives.
- [ ] **Upload** — Jon's step, needs the portal.

**§11.5 Documentation**

- [x] `docs/NOTES.md` (this file), `docs/ARCHITECTURE.md`, `README.md`,
      `CHANGELOG.md`.

**§11.6 Licensing and naming**

- [x] `LICENSE` (MIT) and `THIRD-PARTY-LICENSES.md`, with one open item for Jon
      (5.5).
- [x] The UNA name and logo appear nowhere in the app name or icon.
- [x] "HYROX" is not in the app name or icon. Its use in the store description
      is D1, still Jon's.

### 5.3 Measured on this build

| Item | GUI | Service |
|---|---|---|
| `.text` | 265 816 B | 87 920 B |
| `.data` + `.got` | 4 008 B | 1 440 B |
| `.bss` | 114 748 B | 6 864 B |
| `.stack` | 24 576 B | 10 240 B |
| **Image total** | **409 148 B** | **106 464 B** |

The app is position-independent and loaded whole into RAM, so the image total is
what the kernel must find. The GUI's linker region is `GUI_RAM_LENGTH = 900K`,
raised from the SDK default of 600K in Phase 2 because an LVGL image is larger
than a TouchGFX one — so the GUI occupies **44 %** of its ceiling, with room for
the splits face and target pacing later. `GUI_STACK_SIZE` is 24 KB, also raised
in Phase 2: LVGL's software renderer recurses deeper than TouchGFX's.

`.uapp`: 367 476 bytes, against RunLVGL's 419 740.

LVGL's own static pool needs its own section: see 5.6.

### 5.4 Version tagging — resolved

0.6 item 4 left this open. The answer: `una-app.cmake` calls
`Utilities/Scripts/build-cube/una-version.sh` with the tag-family prefix
`apps-`, and the script then matches only `apps-v*`. **A plain `v0.1.0` tag is
not seen** and the build stays `0.0.0-dev` — which is exactly what the current
binary is.

CLAUDE.md says to tag `vX.Y.Z`. The SDK is the source of truth where the two
conflict, but here they need not: tag **both** on the same commit. `v0.1.0` is
what CLAUDE.md asks for and what a GitHub release wants; `apps-v0.1.0` is what
stamps the binary. Phase 6 does this.

`pack-store-zip.sh` will not let the two drift: it reads the version out of the
`.uapp` filename rather than trusting the manifest, and `--expect-version 0.1.0`
makes it refuse to package a binary that is not actually 0.1.0 — which is what
catches a forgotten tag.

### 5.5 A licensing gap in the SDK, for Jon

We redistribute `assets/fonts/*.c`: LVGL bitmap fonts generated from the Poppins
TTFs the SDK ships. That is redistribution of a derivative of the font, not just
a build artifact, so the font's licence travels with it.

Poppins is published under the SIL Open Font License 1.1, which permits this and
requires the notice to accompany it. But:

- The SDK ships the Poppins TTFs (under `Docs/Tutorials/Buttons/.../assets/fonts/`)
  **with no licence file beside them**.
- The SDK's own `THIRD-PARTY-LICENSES.md` lists TouchGFX, coreJSON and tinycbor,
  and names **neither LVGL nor Poppins** — though LVGL is a submodule under
  `ThirdParty/lvgl` with its own MIT `LICENCE.txt`, and our GUI links it
  heavily.

So our `THIRD-PARTY-LICENSES.md` rests on Poppins' public licensing rather than
on anything in the checkout. **Jon: before publishing under either route,
confirm the licence covering the TTFs the SDK distributes**, and if OFL, add
`OFL.txt` beside our generated fonts. Worth reporting upstream as an SDK issue
either way.

Confirmed by inspection, not assumed: `HybridXRaceGUI.elf.elf.map` contains **no
TouchGFX symbols**. That matters, because SLA0048 forbids subjecting TouchGFX to
open-source terms, and it means the MIT licence on our own code is unobstructed.

### 5.6 The LVGL pool peaks at 91 % — the top risk going into Gate 6

§11.1 asks for the pool peak to be logged. Doing it properly, rather than
glancing at the first screen as Phase 3 did, turned up the most significant
finding of this phase.

`ScreenManager::switchNow()` logs `lv_mem_monitor()` after every screen switch.
Walking the entire app — every menu row, Settings, "on your marks", the race
face, sixteen splits with their toasts, the action menu, finished, saved and
both summary pages:

| | Value |
|---|---|
| Pool size (`LV_MEM_SIZE`) | 40 KB, of which ~36 KB is usable after LVGL's own bookkeeping |
| Steady-state use | 4.4 KB (a confirm screen) to 18 KB (the race face) |
| **Peak** | **91 %**, about 32.7 KB |
| Fragmentation at peak | up to 69 % |

The peak is **structural, not incidental**. `switchNow()` creates and loads the
new screen before deleting the old one, so both widget trees are alive for the
duration of the switch, and the pool must hold the largest such pair. The first
switch of the run logs 50 % — that is the one with no predecessor to hold on to.
The second logs 90 %, and it never comes down, because `max_used` is a
high-water mark.

**Why this matters more than the number suggests.** There is no MMU. An LVGL
allocation that fails does not raise anything; it returns null and a widget
quietly fails to be created, which on the watch is a null dereference at the
next render. Roughly 3 KB of headroom, against a pool that is 69 % fragmented
at the worst moment, is not much of a margin — and every screen we add later
(the splits face, target pacing) spends some of it.

**We cannot make the pool bigger.** `LV_MEM_SIZE` is set in
`una-sdk/Libs/Header/SDK/Port/LVGL/lv_conf.h`, which is SDK-owned and read-only
for us. It applies to every LVGL app on the platform.

**Not changed in this phase, deliberately.** Two fixes look plausible and both
are GUI-architecture changes that want a watch to verify:

1. **Free the old screen before building the new one.** Halves the peak
   directly. The risk is the window where the display's active screen has been
   deleted and its replacement not yet loaded; it is all inside one
   `lv_async_call` so nothing should render in between, but "should" is doing
   real work in that sentence and the current order is the one the SDK's own
   TouchGFX app uses.
2. **`lv_mem_add_pool()`** with a static buffer of our own. The symbol is
   already linked, and the GUI image uses only 44 % of its 900K region, so the
   memory exists. This adds to the heap rather than restructuring anything.

Changing how screens are torn down, in a packaging phase, against a device I
cannot test on, is how a well-behaved app starts crashing in a race. It goes to
Jon as the first thing to decide after Gate 4.

**On the watch this needs watching anyway.** The simulator's LVGL is the same
code with the same pool size, so the figure should carry over, but fragmentation
depends on allocation order and the watch's renderer may differ in detail.
`ON_WATCH_TESTS.md` T21 covers it.

### 5.7 D2 — FIT sport candidates, first round (superseded by 5.9)

`docs/experiments/build-fit-candidates.sh` writes the same simulated Full race
three times, differing only in the session's `sport` and `sub_sport`, and decodes
each with the independent `fitdecode` library:

| File | sport | sub_sport | Decode |
|---|---|---|---|
| `race-training-generic.fit` | training (10) | generic (0) | 4144 records, 16 laps, ordering and all developer fields correct |
| `race-running-generic.fit` | running (1) | generic (0) | same |
| `race-running-track.fit` | running (1) | track (4) | same |

**Jon did, and all three came back bare. What was wrong with them, and what
replaced them, is 5.9.** Whichever wins becomes the default in `ActivityWriter::TrackData`,
which already takes both as parameters — a one-line change.

**A constraint worth knowing.** These are the only combinations available to us.
`SDK/Fit/FitProfile.hpp` declares `Sport { Generic, Running, Cycling, Training,
Walking, Hiking }` and `SubSport { Generic, Treadmill, Street, Trail, Track,
IndoorCycling }`. The public FIT profile has values that would arguably suit a
HYROX race better — `fitness_equipment`, `hiit`, `cardio_training` — but their
numbers are not in this SDK, and CLAUDE.md forbids inventing FIT profile
numbers. If those are worth testing, Jon needs to confirm the numbers first.

The Phase 0 experiment `batched_laps.cpp` now takes the output name and the two
enums as arguments rather than being copied; with no arguments it behaves
exactly as it did in Phase 0, so the original evidence is unchanged.

### 5.9 The first candidate files came back empty-looking, and why

Jon uploaded the three D2 candidates to Garmin Connect and Strava on 22
September 2026. All three rendered almost identically, and almost bare: no
distance, no pace, Moving Time 0:00, no calories, and sixteen laps numbered 1 to
16 with nothing to say which was the SkiErg.

**The question was whether the data was missing or unreadable. It was missing.**
Decoding the file answers it exactly: Garmin displayed every single field we
wrote and nothing else.

| What we wrote | What Garmin showed |
|---|---|
| `heart_rate` on 4144 records | avg 158, max 184, zones, the chart |
| 16 laps with elapsed/timer time | 16 laps, times correct to the second |
| `segment_type`, `round`, `station_id` per lap | **nothing** -- see below |
| *no distance, anywhere* | Distance `--`, Avg Pace `--:--` |
| *no speed, anywhere* | Moving Time 0:00 |
| *no calories* (deliberate) | Total Calories `--` |

So three separate causes, not one:

1. **Distance and speed were never written.** The brief's decision D9 said not to
   write nominal distances, and `ActivityWriter` duly wrote none -- but nothing
   had connected that decision to the fact that distance is what Garmin and
   Strava hang Distance, Pace, and (through speed) Moving Time on. Without it an
   activity looks broken rather than minimal.
2. **The developer fields work perfectly and are invisible anyway.**
   `segment_type`, `round` and `station_id` decode correctly on every lap.
   Neither Garmin Connect nor Strava displays arbitrary developer fields in a
   lap list. They are worth keeping -- they are how HybridX will map a lap back
   to a segment -- but they will never label a lap for a human.
3. **The timer was never stopped.** We wrote a timer-start event and no
   timer-stop. Harmless in practice but not well-formed.

#### What changed

Jon's decisions, 22 September 2026:

- **Distance: every metre the format states.** Runs 1 km each, plus each
  station's own figure, the SkiErg's and the Row's machine metres included.
  Wall Balls are reps and carry none. A Full race totals **10 480 m**.
  `Station` gained a `distanceM` field and `RaceModel::distanceM()` reads it;
  `RaceTemplateTest` pins every value and all three format totals.
- **Lap names: not yet.** Naming a lap needs the FIT profile's
  `wkt_step_name`, which `SDK/Fit/FitProfile.hpp` does not declare, and
  CLAUDE.md forbids inventing FIT field numbers. Instead the app now writes a
  named **workout** ("HYROX Full Race") with one **workout_step** per segment
  and a `wkt_step_index` on every lap, which is as far as the declared fields
  go. Worth raising with UNA: their `WorkoutStep` namespace omits the one field
  that would let any app name a lap.

Also written now: `Lap::TotalDistance`, `Lap::AvgSpeed`,
`Session::TotalDistance`, `Session::AvgSpeed`, and the missing timer-stop event.
Calories stay absent -- there is still no honest source for them.

#### The cost of "every metre the format states"

Distance divided by time is pace, and a consumer app will show it per lap:

| Lap | Distance | Time | Pace shown |
|---|---|---|---|
| RUN 1 | 1000 m | 5:01 | 5:01 /km |
| SKIERG | 1000 m | 3:23 | 3:23 /km |
| SLED PUSH | 50 m | 3:26 | **68:35 /km** |
| SLED PULL | 50 m | 3:29 | **69:44 /km** |
| WALL BALLS | 0 m | 3:44 | -- |
| **Session** | 10 480 m | 1:09:04 | 6:35 /km |

The runs read perfectly. The sleds read as nonsense, because 50 m in three and a
half minutes IS nonsense as a pace even though it is exactly what happened.
Flagged to Jon with candidate C as the alternative (runs only, 8 km, stations
show no pace at all); it is a one-line change to the `kStations` table either
way.

#### The experiment that caused it

`batched_laps.cpp` was a hand-written stand-in for the writer, built in Phase 0
to answer one narrow question about lap ordering. It answered it. But the files
Jon uploaded came from the stand-in, not from the app, so nobody could tell
whether the app would behave the same -- and the stand-in had been copied from
`ActivityWriter` at a point where neither wrote distance.

It is superseded by `fit_race_sample.cpp`, which drives the **real**
`ActivityWriter` and the **real** `RaceModel` over the SDK's kernel test
doubles. What Jon uploads is now what the watch writes, and
`fit_decode_report.py` prints every field a consumer app reads, flagging the
absent ones, so "is it missing or unreadable?" is never an open question again.

### 5.10 Still to do

- **The LVGL pool (5.6) is the first thing to decide after Gate 4.** It is the
  only finding in this phase that could stop the app working rather than just
  look wrong.
- **D2, round three.** Distance is settled (every stated metre, 10 480 m) and
  every step is now named; what remains is whether a race should call itself
  Running, Cardio or HIIT. Candidates E, F and G (5.11).
- **Gate 4 is still open**: Jon's review of the Phase 4 screenshots, the three
  station abbreviations (4.4), and T1–T8 on a watch.
- **Gate 5's last line is Jon's**: uploading the package to the portal.
- **D1** icon artwork, **D2** the sport choice above, **D5** the publishing
  route. MIT is in place, so either route stays open.
- Phase 6: T9–T15 in the field, then tag `v0.1.0` **and** `apps-v0.1.0`.

### 5.11 Labelled laps, and two gaps in the SDK's FIT profile

Round 2 worked: Jon confirmed 10.48 km, 6:35/km avg pace and sixteen laps with
per-lap distance and pace in Garmin Connect. Two questions came back from it --
can the laps be labelled, and would "Cardio" suit the race better than "Running"
-- and both turn on numbers `SDK/Fit/FitProfile.hpp` does not declare.

**Where the numbers came from.** Not from memory, and not invented. `fitdecode`
ships profile tables generated from Garmin's published FIT SDK, so the data
dictionary is readable locally and, better, *checkable*: we write a field and
the same library reads it back under its proper name. That is the standard this
project needs for a FIT constant, and it is met here.

| What we needed | Where the SDK stops | The dictionary says |
|---|---|---|
| A name on a workout step | `field::WorkoutStep` declares message_index, duration, target and intensity -- every field **except** the name | `wkt_step_name` is field **0**, base type string |
| `sub_sport` for a cardio or HIIT session | `enum class SubSport` stops at `IndoorCycling = 6` | `cardio_training` = **26**, `hiit` = **70**, `strength_training` = 20, `indoor_running` = 45 |

**Lap labels: only one route exists.** The FIT `lap` message has no name field
at all -- it carries `sport`, `sub_sport` and `wkt_step_index`, and that is the
lot. So a lap can only be named by pointing it at a named workout step, which is
what the app now does: a workout of one step per planned segment, each step
named from `RaceModel::name()` ("RUN 1/8", "SKIERG", "SLED PUSH"), and
`wkt_step_index` on every lap. Whether Garmin Connect and Strava actually
*surface* that name is what candidates E, F and G are for.

**Worth taking to UNA**, alongside the other findings: `FitProfile.hpp` omits
`wkt_step_name`, which blocks any app on the platform from labelling a lap, and
its `SubSport` enum covers six of the profile's values, which rules out every
studio and gym sport an app might record. Both are one-line additions. The app
works around them by passing raw numbers to `FitWriter`, which is
profile-agnostic by design -- but an app should not have to.

**The default is now running/generic**, because that is the combination Jon
confirmed reads well. `TrackData` keeps sport and sub_sport as parameters, so
whichever of E/F/G wins is a one-line change.

### 5.12 D2 closed, and a flaw in how it was tested

**Jon's decision, 23 September 2026: `sport = Running(1)`, `sub_sport =
Generic(0)`.** That is already the default in `ActivityWriter::TrackData`, so
nothing needed to change, and it is the combination he had confirmed reads well
in Garmin Connect: 10.48 km, 6:35/km, sixteen laps each with their own distance
and pace.

What he reported of candidates E, F and G was that **none of them changed the
activity type Garmin displayed**, which is what made Running the pragmatic
choice: if the field makes no difference, take the one that already works.

#### The test could not have shown a difference

Every candidate file ever sent — three in round one, four in round two, three in
round three — carried the same hard-coded start:

```cpp
const std::time_t startUtc = 1790000000;   // 2026-09-21 14:13:20 UTC
```

Jon's screenshots say **"21 Sept @ 2:13 pm"** in every round. That is this
constant. Ten files, one timestamp, one duration, ten uploads of what Garmin
Connect had every reason to treat as the same activity.

Consumer platforms de-duplicate on start time, and an activity's type is
generally fixed when it is first filed. So the likely explanation for "none of
them take any activity type through" is not that `sport` is ignored — it is that
**Garmin never created a second activity to apply it to**. The first upload of
all, back in round one, was `race-running-generic.fit`; everything since has
been landing on the activity that created, which is filed as Running.

This is a flaw in the test rig, not in the file, and it is mine. Fixed:
`fit_race_sample.cpp` now ends the race at the moment it is written and takes a
"days ago" argument, so candidates are inherently distinct and can be spaced
apart.

#### Whether it changes the answer

Probably not, and Jon should not feel obliged to re-run it. Running is defensible
on its own terms — a HYROX race is eight kilometres of running plus stations, it
gives per-lap pace, and Garmin's running analysis is the richest it has. But the
evidence for it is currently "the alternative did not visibly fail", which is
weaker than it looked.

Two files exist if he wants ten minutes of certainty: `H-running-fresh.fit` and
`J-cardio-fresh.fit`, a day apart and both after the old fixed date. If J files
as anything other than Running, the sport field does reach Garmin and the choice
was a real one; if it still says Running, the field genuinely is ignored and the
decision stands on firmer ground either way.

#### Still unknown: whether the lap names surface

The names are in the file — `fit_decode_report.py` reads all sixteen back as
`wkt_step_name`, "RUN 1/8", "SKIERG", "SLED PUSH". Whether Garmin Connect *shows*
them in its Laps tab has not been confirmed, and the same collision would have
prevented it: a re-upload onto an existing activity need not rebuild its lap
table.

If they do not surface, there is nothing further to try. The FIT lap message has
no name of its own, and a named workout step is the only mechanism the format
offers. The fallbacks are already built: the developer fields, which HybridX
reads directly, and the watch's own summary, which names every split on the
wrist.

---

## Amendment — adjustable run distance (23 September 2026)

### 5.13 Why, and what it touches

Jon's request: a HYROX run is 1 km, but a test run-through is often done at 500 m
or 800 m, and the app had no way to say so. So the run distance is now a
setting, adjustable in **100 m steps from 100 m to 1 km**, defaulting to the
race distance.

The ceiling is deliberate. This exists to make a sim shorter, not to invent a
longer HYROX; anyone wanting more moves one constant in `RaceData.hpp`.

Nothing about the change was architectural, because the plan was always
generated from parameters rather than hard-coded. `buildTemplate()` is untouched.

| Where | What changed |
|---|---|
| `RaceData.hpp` | Bounds, `clampRunDistanceM()`, and `kRunWorkByHundreds` |
| `RaceModel.hpp` | `distanceM()`, `label()` and `work()` take the run distance, defaulted to 1 km so nothing else had to change at once |
| `Settings` | `runDistanceM`, persisted and clamped on load |
| AppConfig | A fifth field, so a coach can set it from the phone; the manifest and the C++ table still agree under `--check-bounds` |
| GUI | A "Run length" row in Settings, and the race face's work line |
| FIT | Run laps carry the shortened distance, and the session gains `run_distance_m` (developer field 13) |

**`kRunWorkByHundreds` is a table, not a formatter.** Ten strings indexed by
hundreds of metres: the watch formats with integers only (brief 14.4), every
caller wants a `const char*` it does not own, and `[10]` can then read "1 km"
rather than "1000 m", which is how the format writes the race distance.

### 5.14 Two things the change made visible

**A shortened run makes it a sim, and the app now says so.** "On your marks"
reads *"Full sim — 16 segments · 500 m runs"* instead of *"Full race"*, and the
FIT workout is named *"HYROX Full Race, 500 m runs"*. An athlete who left the
setting at 500 m by accident finds out before the gun rather than afterwards.
The session's `run_distance_m` means HybridX never has to infer it from the lap
distances either.

**A `Style::Tip` row draws its title over its value.** The first version of the
Settings row was titled "Run distance", which wrapped to two lines and landed on
top of the "500 m" underneath it — legible in neither direction. Caught in the
simulator, not by a build. It is now "Run length", exactly as long as "Split
lock", so if one fits the other does.

Screens: `screens/phase5-settings-run-length.png`,
`phase5-on-your-marks-sim.png`, `phase5-race-500m.png`.

### 5.15 Verified

- 78 host tests, five of them new: the work table, the clamp (swept over every
  value from 0 to 1200 m, asserting the result always indexes the table), the
  per-segment distance, sim totals, and labels.
- A 500 m sim written through the real `ActivityWriter`:
  `fit-candidates/K-sim-500m-runs.fit`. 6 480 m total, run laps at 500 m,
  stations untouched, `run_distance_m = 500`.
- Watch target and simulator build clean.

---

## Amendment — SDK pin bumped to a7a995a1 (23 September 2026)

### 5.16 Why

Jon asked whether development had tracked the latest SDK. It had not: the pin
set in Phase 0 (0.2) was `b0f8955e`, and by 23 September `main` had moved five
commits ahead. Checked properly rather than assumed stale-and-fine.

`git log --stat HEAD..origin/main` showed four fixes plus the docs commit that
describes them, all landed the same day (21 September, 18:51-21:57), all in the
message-lifetime area:

- **`fix(simulator): destroy messages the way the watch does, and stop leaking
  them`** -- the simulator called `delete msg` (a virtual dispatch); the watch
  destroys messages non-virtually, because a message is constructed inside the
  allocating app's own image and the kernel frees that image on unload. A
  message type with a declared destructor would previously run it in the
  simulator and silently not on the device -- exactly the divergence a
  simulator exists to catch, inverted.
- **`fix(simulator): zero message storage on allocation, as the watch does`**
  -- the kernel's allocator memsets a block; the simulator's did not, so an
  uninitialised field read as garbage in the simulator and zero on the watch.
- **`fix(port): return queued custom messages before the GUI exits`** -- the
  GUI process used to exit holding up to ten pool blocks in its own queue,
  which the kernel's drain cannot see and which are then lost for the life of
  the boot. Now each queued message is answered FAIL and released on exit.
- **`docs(sdk): message lifetime rules...`** -- writes the above down where an
  app author can find it (`sdk-overview.md`,
  `Docs/TouchGFX-Port-Architecture.md`), and fixes several of the SDK's own
  tutorial examples that violated the rules as written (IDs outside the
  application-specific range, a `std::string` member on a message type, a
  payload four times the pool ceiling).

### 5.17 Checked before bumping, not after

Every rule the docs commit states, this app already followed -- checked by
reading `Commands.hpp`, not assumed: no message type declares a destructor, and
every field of every message struct has an explicit in-class default (`= 0u`,
`{}`), so none of them was depending on the old simulator's un-zeroed memory to
happen to work. Nothing here was a latent bug the fixes exposed.

Then verified rather than inferred: fetched `origin/main`, checked it out in a
scratch worktree (`git worktree add`, not touching the working `una-sdk/`
until this was through), and built all three targets against it with zero
changes to our code --

```
host tests:  78/78 pass
simulator:   builds clean, linked
watch:       builds clean, .uapp produced
```

then ran a short race through the simulator against the new pin specifically
to exercise message traffic under the changed destroy/zero/drain behaviour --
split, undo menu, exit -- and watched the log: settings load warning (expected,
first run), then at exit the GUI's queue draining exactly as the new fix
describes (`clearGuiQueue`, `clearCommonQueue`, `Queues cleared`). No crash, no
assert, screens identical to before.

### 5.18 Bumped

`una-sdk/` now checked out at `a7a995a1` (`apps-v1.5.0-rc4-8-ga7a995a1`), five
commits past the Phase 0 pin. `README.md` and `THIRD-PARTY-LICENSES.md`
updated; §0.2's table is left as the historical record of what Phase 0
actually pinned, not rewritten.

Worth doing rather than leaving alone: the two simulator fixes make the
simulator match the watch *more* closely, which matters more here than on a
project that can just test on hardware -- our entire verification strategy
through Phase 5 has been "prove it in the simulator, because there is no
watch." A simulator that now destroys and zeroes messages the way the device
does is strictly less likely to pass something that then fails on hardware.

No code changes were needed anywhere in `hybridx-race/`. This is a pin bump,
not a phase.

### 5.19 D1 closed — real icon from Jon's artwork

Jon supplied three brand files: the X mark on white (`1402x1122` PNG, no
alpha), the same mark on black (JPEG, lower-res, same dark ink — not a
separate light variant), and a "HYBRIDX.CLUB" wordmark lockup (`1400x785`,
genuinely transparent, too wide for a square icon). Used the white-background
PNG as the extraction source: highest resolution, no compression artefacts,
unambiguous background to key out.

Pipeline (ImageMagick, not committed as a script — one-off, see the command
history below rather than `docs/experiments/`): key the white background to
transparent (`-fuzz 12% -transparent white`), trim to the mark's bounding box,
resize to fit inside a 44x44 / 22x22 inner box preserving aspect, then centre
on a transparent 60x60 / 30x30 canvas (`-gravity center -extent`). Matches the
platform's own convention, confirmed by inspecting
`una-sdk/Examples/Apps/{Running,RunLVGL,Workout}/Resources/icon_60x60.png`:
transparent background, a single-colour glyph, not an opaque tile.

**Colour is not the brand's literal black.** The watch UI background is
black (confirmed from `docs/screens/*.png`, corner pixel `srgb(0,0,0)`), and
Jon's mark is near-black ink (`srgb(19,20,20)`) — composited together the X
is essentially invisible (see the comparison below). None of the three
supplied files had a light-coloured variant: the "on black" JPEG is the same
dark mark rephotographed on a black backdrop, not a reversed lockup. Recoloured
the extracted mark's fill to white, keeping its alpha (shape) exactly as
supplied — a standard knockout/reversed treatment for a dark background, not a
redraw. This is a judgement call Jon didn't get to weigh in on before it
shipped; flagging it here and in my reply to him so he can ask for a straight
black version, or a proper reversed lockup of his own, if he'd rather.

Verified: composited both the black and the white version over a black square
at 60x60 — black-on-black reads as a faint charcoal ghost, white-on-black
reads as a clean mark. Ran the SDK's real `app_merging.py` icon path (not a
reimplementation) via a full watch build: `validate_icon_size` accepted both
dimensions, `App icons are ON`, merge completed, `.uapp` produced. Simulator
and host tests rebuilt clean (icon-only change, no code touched, 1/1 tests
still pass). `pack-store-zip.sh` re-run clean; `icon.png` in the resulting zip
is now 743 B (was the old opaque teal placeholder) and both validators still
pass.

Updated `THIRD-PARTY-LICENSES.md`'s icon note and §0.12's D1 default (below)
to drop "placeholder"; left 2.4's placeholder note as the historical record of
what Phase 2 actually shipped, same convention as 5.18 above.

### 5.20 Watch-safe builds come from CI; a correction (24 September 2026)

**The correction.** On 23 September Jon was sent `HybridXRace_0.0.0-dev.uapp`
from this container "for hardware testing". It was linked with the 0.4
workaround: `build/CMakeCache.txt` has
`CMAKE_EXE_LINKER_FLAGS=…/syscall_stubs.o`. 0.4 and W1 both say such a build
must not go on a watch, and that should have been said when the file was sent.
Jon has been told not to install it.

**The fix.** UNA's own CI builds every example app inside the public image
`xanderhendriks/stm32cubeide:16.0`, putting ST's `arm-none-eabi-gcc` and `make`
from the bundled STM32CubeIDE on `PATH` (`una-sdk/.github/workflows/apps-ci.yml:80-153`).
`.github/workflows/watch-builds.yml` does the same for this repository:
- same image and tag;
- same apt mirror setup;
- same pinned action SHAs;
- the SDK cloned at the pinned `a7a995a1`;
- plain `cmake` + `make` with **no stubs**.

It uploads one artifact, `watch-apps`, with a `.uapp` per app. A second job runs
the host tests on a plain runner.

**From now on:**
- CI artifacts are the only builds that go on a watch. This satisfies W1
  without Jon installing STM32CubeCLT.
- Container builds (`hybridx-race/build`) remain useful as fast compile checks,
  and are labelled as such.
- README "Installing on a watch" now starts with where to download the artifact.

The first CI run compiled everything with ST's GNU Tools for STM32 13.3.1
and then failed to link: `ld: cannot open map file …/Output/HybridXRaceGUI.elf.elf.map`.
`Output/` is git-ignored, so a fresh clone has none. Locally it had always
existed, so this was never seen. The CMakeLists now creates it
(`file(MAKE_DIRECTORY "${OUTPUT_PATH}")`), which also fixes a first build from a
fresh clone on Jon's machine.

---

## Amendment — giving Strava what it computes laps from (1 October 2026)

### 5.17 What the first real race showed

Jon's first Roxzone-on test (400 m runs, 31 laps, `una-running-20261001-1248.fit`)
decoded correctly: every lap's `segment_type`, `round`, `station_id` and distance
matched the plan, laps contiguous, 5 680 m. Strava and the UNA app agreed with the
file (5.68 km, 49:08, 145/180 bpm). Three things were still wrong or missing:

| Finding | Cause |
|---|---|
| Laps summed to 48:52, session said 49:08 | `msToSec()` rounded each lap's duration down on its own: up to a second lost per lap, 16 s over 31 laps |
| Strava showed no pace graph or splits | The per-second records carried **no distance**. Strava and Garmin build lap pace, splits and moving time from that series, not from lap totals |
| Laps not marked as button presses | `lap_trigger` was never written |

Not changed: about 6 % of records have no `heart_rate`. That is the existing
trust gate (`Service::prepareRecordData`), the raw `hr_optical` is still there.

### 5.18 What changed

- **`RecordSpool.hpp`** (pure, host-tested). A distance can only be spread
  across a segment once the segment is over, so the open segment's seconds wait
  in a spool and are written at the split with the distance **ramped** evenly,
  ending on exactly the total of the completed segments. Writing it live would
  step by a kilometre in one second (a 1000 m/s "speed"), and Strava would see
  almost no moving time.
  - Distance never goes backwards, so an undone and redone split is not counted
    twice (the spool ramps from the highest distance already written).
  - 480 seconds of 12 bytes (5.8 KB), allocated once per race, not per tick. A
    longer segment writes its oldest seconds flat rather than losing them. If the
    allocation fails the records carry the completed-so-far distance, flat.
  - A pause writes out what is waiting first, flat, so the timer-stop event never
    lands before older records. The rest of that segment ramps after resume.
  - **Cost: a crash loses the open segment's records** (at most a few minutes of
    heart rate), where before it lost nothing. Laps were never recoverable.
- **`LapTiming.hpp`** (pure, host-tested). A lap's two ends are rounded, then
  differenced, so each lap starts where the last ended and the laps sum to the
  session exactly.
- **`lap_trigger` = manual** on every lap. Field 24, value 0, checked against the
  profile tables fitdecode generates from Garmin's SDK. Not in `FitProfile.hpp`.
- **Record `distance`** (field 5, scale 100) written on every record.

### 5.19 What it means in Strava (not yet verified there)

Zero-metre laps (Roxzone, Wall Balls) are stationary in the distance series, so
Strava will probably **drop them from moving time**: expect Moving Time well
below the 49:08 elapsed, and a pace per km computed over moving time. The
activity's distance is unchanged, and Jon has noted it still counts 5.68 km as a
run where about 3.2 km was run; the only way to avoid that is a Workout sport
type, which D2 declined. Strava's lap view should now have distance and pace per
lap; whether it displays all 31 is the thing to look at on the next upload.

### 5.20 Verified

- 89 host tests (78 + 8 for the spool, 3 for lap timing).
- `ActivityWriter.cpp` and `Service.cpp` compile warning-free against the pinned
  SDK (`-fsyntax-only`; the watch image comes from CI).
- `docs/experiments/fit_replay_race.sh` drives the real `ActivityWriter`, spool
  and lap timing over the 31 laps of the 1 October test. `fit_decode_report.py`
  now knows the Roxzone-on sequence and checks what a consumer computes from:
  laps sum to the session, contiguous, manual, distance on every record and
  monotonic, last record = session distance, each lap's distance in the records
  equals its total, no second faster than 10 m/s. The 1 October file fails the
  first three and the record-distance checks; the replay passes all.
- **Not verified:** `Service` itself (it needs the kernel and a watch). The wiring
  is `recordSecond` / `closeSpoolSegment` in `Service.cpp`; the replay mirrors it.

---

## Amendment — final pass before submission (7 October 2026)

A full review of the app ahead of the UNA App Development Competition
(deadline 30 October 2026): the race model, the service, the FIT writer, the
screens, and the simulator driven through every screen and through two races
back to back. Two real bugs, four smaller ones and a clipped title, all fixed
here. Nothing in the race timing or the FIT lap layout changed.

### 5.21 A second race in the same session would not start

**Found in the simulator**, by saving a race, pressing R2 back to the main menu
and starting another. The service logged `Race already in progress`, and the
race screen sat frozen on "RUN 0/8 · 1 km · 9 of 8", 0:00, with the split
button doing nothing until the app was closed and reopened.

**Cause:** `RaceModel` ends at Saved or Discarded, as brief 7.3's table does,
and `start()` needs Idle. Nothing went back to Idle. Discard hid it, because
Discard exits the app; Save does not.

**A second effect of the same cause:** `processRace()` runs while the state is
not Idle, and it calls `connectSensors()`. So 500 ms after a save switched the
sensors off, they were switched back on (heart rate, IMU fusion, battery)
behind the summary screen, until the app closed.

**Fix:** `RaceModel::reset()`, Saved or Discarded (or Idle) back to Idle. It
refuses while a race is running, paused or finished but unsaved, so it can
never forget a race. The service calls it at the end of `saveRace()`, in both
the save and the discard paths. Four host tests, including the frozen-screen
sequence itself. Re-run in the simulator: the second race starts at RUN 1/8 and
splits, and the log shows no sensor restart after the save.

### 5.22 Run length set on the phone was ignored

5.13 added `runDistanceM` to AppConfig "so a coach can set it from the phone",
but `loadConfiguration()` never read it and the settings save never wrote it
back. A store install would offer it at install time (`Docs/app-config-fields.md`:
the companion app asks for the fields when the app is installed) and then
ignore it.

**Fix, and a change to how all four fields load:** a field overrides
`settings.json` only when the values file holds it (`AppConfig::has()`). An
absent field is the app's default, not a choice. Reading the default as before
would have reset a watch choice on every launch for a USB install (which has no
values file), and would have reset every existing watch's run length to 1 km
on upgrade, because no values file written so far holds `runDistanceM`. The
watch writes run length back with the other three.

Checked in the simulator with hand-written files: no values file keeps the
watch's 800 m and Roxzone on; a file holding only `runDistanceM: 500` changes
run length alone ("Full sim · 31 segments · 500 m runs", "500 m" on the race
face); a file holding all fields wins on all; 650 m (the phone checks only the
range, there is no step key) rounds down to 600 m, which the field's
description now says. Changing run length on the watch writes
`{"roxzoneSplits":false,"runDistanceM":500,...}`.

### 5.23 Target finish withdrawn from the phone

`targetFinishMin` was in the manifest, so the phone offered it, but nothing
used it: target pacing (F14) waits on D6. It is out of the manifest and the
field table until F14 ships. `Settings::targetFinishMin` stays, unused, as
F14's hook. An old values file that holds it keeps it: `AppConfig::save()`
copies undeclared keys through. The CI workflow now checks Race's manifest
against its field table, as it already did for Streak: the header said CI did,
but it did not.

### 5.24 Smaller fixes

| Finding | Fix |
|---|---|
| The session's and the summary's average and maximum heart rate came from every sensor sample: pauses, the wait on the Finished screen, and samples the trust gate keeps out of the laps. They could disagree with the laps | `RaceModel::heartRateTotals()`: sum and count over the laps' own samples. Three host tests |
| The five-minute autosave and a forced exit called `finishRace()` even for a race already finished, replaying the long finish buzz with the athlete elsewhere | `bankRace()`: finish (with its signal) only a race still running or paused, then save |
| The status face's clock ignored the watch's 12-hour setting | `ClockText.hpp`, pure and host-tested (four tests). The simulator has no 12-hour setting, so T24 checks it on the watch |
| `if (!raceStarting \|\| true)` in `onSegmentOpened()` | Removed with its parameter |

### 5.25 Visual

- **The title was clipped at both ends** on the main menu, "On your marks" and
  the Saved screen. The SDK title label is 120 px wide (`Title.cpp`, x 60) and
  "HYBRIDX RACE" in italic 18 is wider. Now "HybridX Race", which fits.
- **The FIT workout name** was "HYROX Full Race", which Garmin Connect can show.
  It is now "HYROX-format full race" (or "half, rounds 1-4" / "5-8", then
  ", 500 m runs" for a sim; 41 bytes at most), describing the format the way the
  store text does, in line with D1. Jon to say if he prefers the old wording.
- **Left as it is:** "Roxzone splits" on Settings wraps to two lines and sits
  close to its toggle, but does not touch it (about 2 px on the watch).
- Store previews (`Resources/previews/`) and `docs/screens/phase4-*` refreshed
  from a new capture.

### 5.26 Verified

- 100 host tests (89 + 11).
- Simulator and watch target build with no warnings in our code. The watch
  build here is a compile check with the stubs (5.20); the installable `.uapp`
  comes from CI.
- `validate_app_config.py`: 4 fields, table matches.
- `fit_decode_report.py` on a simulated full race: 16 named laps that sum to
  the session, contiguous, manual, distance on every record, 10 480 m. Two
  checks fail (a lap's distance in the records, and no second faster than
  10 m/s) because the capture script splits a 1 km run after 4 s. The
  unchanged code fails them identically on the same script, and real-length
  laps pass them (5.20).
- **Not verified:** T22-T24 in `ON_WATCH_TESTS.md`, on the watch.

### 5.27 Before uploading

- No version tags exist yet, so every build, CI's included, is `0.0.0-dev`.
  The release commit needs `v0.1.0` and `apps-v0.1.0` (5.4), then
  `pack-store-zip.sh --expect-version 0.1.0`.
- `APP_ID` is still the development ID: create the app on the portal first and
  put its ID in `CMakeLists.txt` and the manifest (2.3, 5.2).
- The Poppins licence question (5.5) is still open.

---

## Amendment — what names an activity on Strava (8 October 2026)

### 5.28 The question, what the code says, and round 5

**Jon's observation:** activities from the built-in apps reach Strava (through
the UNA app) as "generic - UNA Watch" for Workout and "running - UNA Watch" for
Running. Can an app choose its own?

**Established from the repository:**

- The built-in apps differ in the FIT session's `sport`: Workout writes Generic
  (`Examples/Apps/Workout/.../ActivityWriter.cpp:256`), Running writes Running.
  Race writes Running / Generic (D2).
- "UNA Watch" is `fit::kProductName`, written to `file_id.product_name` in every
  file (`SDK/Fit/FitProfile.hpp:64`).
- The `.json` sidecar carries an `activity_type` string ("workout", "running",
  "race"). It does not appear in the title Jon sees: Workout's sidecar says
  "workout" and the title says "generic".

So both titles fit "sport, then product name". **Not known:** who builds the
title. The UNA app does the Strava upload (OAuth, 5.x of the Streak notes) and
only its string table has been read.

**D2 should be re-tested.** 5.12 concluded that the sport field made no
difference to what Garmin showed, on files that all carried the same start time
and so could not have shown one. Jon's observation is evidence that sport does
reach the title, at least through the UNA app.

**Round 5** (`docs/experiments/build-fit-candidates.sh`), four files, each a day
apart so they land as separate activities, uploaded to Strava by hand:

| File | What differs from N1 |
|---|---|
| N1 running as the app is | nothing: Running / Generic, as Race writes it |
| N2 training | `sport` = Training (10), declared in `FitProfile.hpp` |
| N3 running + profile name | `session.sport_profile_name` = "HybridX-Race" |
| N4 HybridX everywhere | workout name, `sport_profile_name` and `product_name` all "HybridX" |

A by-hand upload bypasses the UNA app, so it shows what Strava does with the
file itself. If Strava names all four alike ("Morning Run"), the "- UNA Watch"
title is built by the UNA app, which is worth knowing. If it picks up N3 or N4,
we have a field an app can set. Whether the UNA app's sync honours it is a
separate step (a file copied to the watch's `Activity` folder is unverified).

**Code changes this needed (default output byte-identical, checked):**
`ActivityWriter::AppInfo` gained two optional strings, `sportProfileName`
(session field 110, string: the number is the public FIT profile's, read from
fitdecode's tables like `wkt_step_name` in 5.11) and `productName`. Both empty
by default, and the app sets neither. A file written with the old defaults is
byte-for-byte what it was (`cmp` on files made in the same second).

**A flaw in the older generator, fixed:** `fit_race_sample.cpp` wrote records
with no distance, so its files were not what the watch writes since 5.18, and
would have shown Strava no pace graph. It now goes through `RecordSpool` as
`Service` does. All eight consumer checks in `fit_decode_report.py` pass on the
new files, including the two that failed in 5.26.

`fit_naming_report.py` prints the naming fields of any file. The script no
longer deletes the earlier rounds' H, J and K files, which are evidence.

### 5.29 The portal's App ID (10 October 2026)

Jon created the app on apps.unawatch.com (name "HybridX Race") and the portal
issued App ID `5C4D6F49335E5E17`. It replaces the development ID `8C345EF26E3350E7` in
`HybridXRace-CMake/CMakeLists.txt`, `Resources/app-manifest.json` and the
simulator's `CMakeLists.txt`. The experiments under `docs/experiments/` keep
the old ID: it is only a label in their test files. `pack-store-zip.sh` still
treats the old one as the development ID and refuses it for a release.

### 5.30 Release 0.1.0 (10 October 2026)

PRs #17 and #18 merged; Jon reports T22-T24 passed on the watch. `CHANGELOG.md`
gains a 0.1.0 section, and the release commit is tagged `v0.1.0` and
`apps-v0.1.0`. CI builds the tag with `--expect-version 0.1.0`, so its
`race-store-zip` artifact is `HybridXRace-0.1.0.zip` with the portal's App ID,
or there is no zip at all. That zip is the upload.

### 5.31 The portal rejects the manifest the SDK documents (11 October 2026)

Uploading `HybridXRace-0.1.0.zip` (CI, tag `apps-v0.1.0`) to apps.unawatch.com
failed at "Valid app-manifest.json": *JSON validation error in file
app-manifest.json: (root) must NOT have additional properties*. The `.uapp`
itself passed. The manifest follows `Docs/app-config-json.md` as pinned
(rev 1.05), whose newer keys are `manifest_version` (1.05), `configFile` and
`configFields` (1.04) and `minKernelVersion` (1.02, was `minSdkVersion`). The
SDK's own schema (`app-config.schema.json`) only constrains the config keys,
so nothing local could catch it. The portal appears to validate against an
older key set, like the example in `Docs/assets/config-json.png`
(`minSdkVersion`, no `manifest_version`, no config fields).

**SDK and portal disagree: report to UNA.** Three test zips, same CI `.uapp`,
manifest only changed (made from the CI zip, not rebuilt): A drops
`manifest_version`; B also drops `configFile`/`configFields`; C keeps only the
example's keys, with `minSdkVersion`. Whichever the portal accepts decides
the packager change. If B or C is needed, the phone settings (T23) are lost
until the portal catches up with the SDK.

**Resolved the same day.** A to C failed (C also showed the portal *requires*
`manifest_version`, `description` and `minKernelVersion`, so it is not an old
schema). UNA's own example manifests (`Docs/Tutorials/Files` and `Waypoint`)
carry every key ours did except `previews`. Test D, the original manifest
without the `"previews"` key, previews folder kept, **was accepted and is
uploaded**. So the one key the portal rejects is `previews`, which
`Docs/app-config-json.md` documents. `Resources/app-manifest.json` drops it, and
`pack-store-zip.sh` strips it from any staged manifest. Worth telling UNA: their
docs and portal disagree on it.

---

## Amendment — UNA SDK v1.6.0 reviewed; pin not yet moved (14 October 2026)

This is the shared record for all the apps in this repository (Streak, Trail,
Intervals, Run, Weigh-in and Velocity point here). Notes only at the time: no
code, pin or CI change. The pin was moved afterwards: see 5.28.

### 5.21 Where we stand

| | |
|---|---|
| Pinned (`UNA_SDK_REF` in `watch-builds.yml`) | `a7a995a1` (22 Sep 2026; 17 commits *before* the `sdk-v1.5.0` tag) |
| Latest SDK release | `sdk-v1.6.0` = `bd04a5b8` (13 Oct 2026, "Una Watch 1.6.0") |
| Distance | 83 commits from the pin to v1.6.0 (17 of them up to v1.5.0) |
| SDK ABI (`KERNEL_INTERFACE_VERSION`) | 3 at the pin **and** at v1.6.0 |
| `abi_kernel_map.json` | identical at both: ABI 3 -> kernel firmware **1.4.0** |

So the v1.6 SDK does not raise the kernel floor: `minKernelVersion` stays
1.4.0 for every app, and apps built on v1.6 are not gated to firmware 1.6 by
the packer. Read from the SDK, not inferred. **Not established:** whether the
v1.6 *features* below need firmware 1.6 on the watch. The release notes do not
say, and I found no separate firmware changelog (UNA site, search). Ask UNA
before promising any v1.6 feature to users (and see 5.24).

So we are actually behind v1.5.0 as well as v1.6.0. The README/NOTES wording
`apps-v1.5.0-rc4-8-ga7a995a1` is the `git describe` of the pin, not a release.

### 5.22 What v1.6.0 contains

From the GitHub release notes and the 83 commits (headers diffed against the
pin):

**Watch users**
- Structured workouts in Running: steps with live pace or heart-rate target
  gauge, zone alerts, a beep each second near a step's end. Workouts are FIT
  workout files, loaded over USB for now (phone support "to come"). The
  built-in Intervals mode now runs on the same engine, one lap per step.
- Steadier pace: GPS speed corrected against the position track, pace smoothed
  over 8 s.
- Use the watch while charging (Back exits the charging screen); face picker
  lists up to 99 faces.
- Reliability: daily steps and health data survive a hard reboot; a flooding
  app no longer resets the watch.

**Developers (additive; nothing in the diff removes or changes an existing
API we call)**
- New `SDK::Workout` library (`Libs/Header/SDK/Workout/`): `WorkoutEngine`,
  `WorkoutProgram`, `Intervals` builder, `TargetGauge`, `WorkoutAlerts`,
  `WorkoutLibrary`, `ScheduleState` (needs `UNA_SDK_SOURCES_JSON`),
  `StepLabel`. CMake: new `UNA_SDK_SOURCES_WORKOUT`, now part of
  `UNA_SDK_SOURCES_SERVICE`; `StepLabel.cpp` also joins the GUI source sets.
- New `FitWorkoutReader` / `FitWorkoutWriter` (in `UNA_SDK_SOURCES_FIT`);
  `FitProfile.hpp` extended. `--gc-sections` drops them from apps that do not
  use them.
- New `Metrics/GpsSpeedFilter.hpp` (the pace correction).
- Buzzer notes carry a pitch: `IBuzzer::Note::frequency` and
  `RequestBuzzerPlay::Note::{reserved, frequency}`, 500-20000 Hz, 0 = default.
  Uses former padding; `Note` stays 8 bytes (static_assert). A kernel without
  it plays every note at the default pitch.
- Shared, read-only `:/Workouts` folder (and `:/Workouts/Schedule`, files
  named `YYYY-MM-DD.fit`), read through `WorkoutLibrary`. Also read-only `:/`
  volume-root folders beside SharedData, and a documented SharedData
  convention (docs commits `5b82605`..`ee53d24`).
- LVGL: `LV_MEM_SIZE` now overridable per app (default still 40 KB; RunLVGL
  sets 56 KB); `WheelMenu::setCircular(bool)`; per-slot hints
  (`itemTip`, `centerTipColor`).
- Simulator keeps volume-root paths in a `Volume` folder; host test doubles
  list files in the in-memory file system.
- IMU frames timestamped from the BMI270 hardware counter.

**Between the pin and v1.5.0** (the pin was cut before the tag): over-aligned
and nothrow `new` no longer pull the exception runtime into every app;
`APP_GLANCE_INTF` withdrawn in CMake (the error says what to do); font pruning
and a CI font check; `ACCELEROMETER` documented in m/s^2 and `FUSION`
acceleration as including gravity. `APP_GLANCE_INTF` was checked: no app in
this repository sets it, so its withdrawal does not affect us.

### 5.23 What it means per app (assessed from headers and diffs, not built)

| App | Effect | Action |
|---|---|---|
| Race | None required. Buzzer pitch could separate split/finish cues; `GpsSpeedFilter` is an option for run pace. | none now |
| Streak | Counts activities from any app: structured-workout runs are ordinary activities, but confirm the FIT files from v1.6 Running (laps per step) still parse in its reader. Glance builds are unaffected by the `APP_GLANCE_INTF` withdrawal. | test on the new pin |
| Trail | Pitched buzzer could make the off-course alert distinct. Copies RunLVGL (`a7a995a1`); RunLVGL changed a lot in v1.6 (Service.cpp, Commands.hpp). | do not re-sync; copy stays verbatim at its pin |
| Intervals | **Overlaps** UNA's own structured workouts (FIT files, `:/Workouts`, on-watch builder `buildIntervals()`). Ours is JSON files in `Workouts/`. | Jon's decision: stay JSON, read FIT too, or defer to UNA's. Raise before P2/P3 work |
| Run | Copies RunLVGL (`a7a995a1`). GpsSpeedFilter changes the speed behind pace; may shift the VO2max estimate's speed input. | re-check a field-test run on the new pin before trusting comparisons with Garmin |
| Weigh-in | Glance builds unaffected (see Streak). LVGL pool and Wheel changes are opt-in. | test on the new pin |
| Velocity | IMU timestamps from the hardware counter are directly relevant to the probe (V0) and to rep timing. | read `SensorsLayer.md` at the new pin before the V0 probe |

### 5.24 Plan to align (done in 5.28)

Same method as 5.17-5.18, done on a branch:
1. Check `LV_MEM_SIZE` and message-struct use in each app against the diffs
   above (`APP_GLANCE_INTF` already checked).
2. Scratch worktree of the SDK at `sdk-v1.6.0`; build host tests, simulator and
   watch targets for all seven apps with no code changes; run the simulator
   sessions each app's phase notes describe.
3. If clean: move `UNA_SDK_REF` to `bd04a5b8`, update `README.md` (it says
   `apps-v1.5.0-rc4-8-ga7a995a1`), `THIRD-PARTY-LICENSES.md`, and the pin
   mentions in each app's NOTES (those are historical for the copies of
   RunLVGL: leave them).
4. Ask UNA: does a v1.6 feature need firmware 1.6 on the watch, and is there a
   firmware changelog? Until answered, keep `minKernelVersion` at the
   packer-derived 1.4.0 and do not use `frequency` as the only way to tell cues
   apart.
5. Tag nothing; releases are separate.

### 5.25 Decisions after the v1.6 review (Jon, 14 October 2026)

| App | Decision |
|---|---|
| Intervals | **Retired.** UNA is developing structured workouts in Running; ours would duplicate it. Code and notes stay in the repo for reference, nothing further is built. A workout-*building* platform is a possible later opportunity (UNA may have one planned): not started. |
| Run (VO2max) | Update with the changes in UNA's updated Run app (RunLVGL at v1.6.0), including `GpsSpeedFilter`. Re-sync is a deliberate step: the app was a verbatim copy at `a7a995a1`, so diff first. Field-test numbers before and after will not compare directly. |
| Race | (a) **Pace-plan mode**, a configurable option when setting up the activity; targets are user-entered (no invented HYROX pacing data). (b) **Distinct cues** via buzzer pitch. (c) Explore structured workouts (see 5.26). (d) **Field test of burpee and wall-ball rep counting** from the IMU. |
| Streak | **No change.** It needs to see every activity, and v1.6 does not widen what it can see. Stays as is. |
| Trail | Take the alert improvements (deadband/dwell, repeat-after-gap, distinct tones). **Still blocked** on getting GPX files onto the watch: UNA has no phone delivery; the BLE route (Route Sender) remains the plan. |
| Weigh-in | Small update: entry screens (non-circular wheel, per-item hints). |
| Velocity | Not mentioned: unchanged (still at brief stage). |

### 5.26 Can an app put workouts in `:/Workouts`? (answer from the SDK)

**No.** `Docs/shared-data.md` (SDK `ee53d24`): folders at the volume root, today
only `:/Workouts`, "are read-only to apps. Opening a file in one for writing
returns `false`, and so do `write()`, `truncate()`, `rename()`, `remove()` and
`mkdir()`." So Race cannot drop preformatted workouts there on install.

Caveats worth knowing:
- The **simulator does not enforce this**: a write to `:/` succeeds there and
  fails on the watch. Never test a write to `:/Workouts` in the simulator and
  trust it.
- The only writable path out of an app's root is `../SharedData/`. But
  `SDK::Workout::Library` scans only `:/Workouts` and `:/Workouts/Schedule`
  (constants in `WorkoutLibrary.hpp:38-40`), so UNA's Running would not list
  files from `SharedData`.
- Users (or a phone/desktop tool) can seed `:/Workouts` over USB; the folder is
  visible as mass storage. That is the route for a coach platform today.
- **Not established:** whether an installed `.uapp` can carry extra data files
  that land in the app's own folder. Check the packer before relying on it.
- What an app *can* do: read FIT workouts with `FitWorkoutReader` from any path
  it can open (its own folder, or `:/Workouts`), and run them with the SDK
  engine inside its own screens. So Race could ship its own HYROX sessions as
  data and run them itself, but not make them appear in UNA's Running.

### 5.27 Next steps, in order (each its own phase, plan mode first)

1. Pin bump to `sdk-v1.6.0` (5.24 method), all apps built and tested.
2. Run: re-sync to RunLVGL v1.6.0 and add `GpsSpeedFilter`.
3. Race: pace-plan option and distinct cues; then the structured-workout
   exploration; the rep-count field test needs a probe plan first (shared with
   Velocity's V0).
4. Trail alert work and Weigh-in entry screens.

### 5.28 Pin moved to sdk-v1.6.0 (14 October 2026)

`UNA_SDK_REF` is now `bd04a5b8ebc7cb56cdbabe7071bad0468f9f7249` (`sdk-v1.6.0`), up from
`a7a995a1`. No app code changed. Done the 5.17 way: verified in a scratch checkout of the tag
(submodules initialised; `ThirdParty` is the same tree at both commits, so LVGL is unchanged)
before the pin was edited.

**Host tests, same on both SDKs** (old pin run first as the baseline): Race 100, Streak 115,
Trail 144, Intervals 113, Run 58, Weigh-in 113, all passing. Race's core is pure, so its tests
only use the SDK's test framework; the other four compile SDK sources.

**Simulators**, all six built against v1.6.0 (Ninja, Debug) with no errors. Warnings: 45 against
44 on the old pin, the one extra being the SDK's own new `WorkoutLibrary.cpp:184`
(`-Wformat-truncation` on a `snprintf` whose file-name length the code already checks is under
64 bytes, so benign; SDK code, not ours to edit). Each simulator ran 12 s under Xvfb with no
crash or assert. Race was driven through its full capture script (`capture_screens.sh`, 20
screens) and ended with the same queue-drain log lines as in 5.17.

**Not done locally:** the watch target. The container has no ST toolchain, and Ubuntu's compiler
only links with stubs (5.20), so the watch build is CI's job. The push triggers `Watch builds`;
its result:

**CI, run 136 on `66ea2c2`: green.** Every app built with ST's toolchain on the new pin and
the host-test job passed. Artifact sizes against the last green run on the old pin (run 135):
`watch-apps` 1,781,923 bytes against 1,796,417 (a zip of all the `.uapp` files, so a total, not
per app; 0.8% smaller, no sign the new Workout sources are being linked into apps that do not
use them), `race-store-zip` 243,783 against 243,624, `weighin-store-zip` 196,298 against
203,150. Per-app `.uapp` sizes were not compared. The real `una-sdk/` checkout is now at
`bd04a5b8`, so new sessions follow the pin.

**Still unproven:** nothing here has run on a watch. A watch build that compiles and links says
nothing about v1.6 behaviour on the device, or about which firmware the new features need.

**Found along the way**
- The simulator links its binary into each app's own `build/bin` (git-ignored), not into the
  chosen build directory, so a build against another SDK silently replaces the one you were
  about to run. Rebuild before running after switching SDKs.
- `APP_GLANCE_INTF` is withdrawn in v1.5 and no app sets it. The two glance apps are
  `APP_TYPE Glance`, so only their packed header byte changes (0x22 to 0x02, both read as a glance).
- SDK ABI is 3 at both commits, so `minKernelVersion` stays 1.4.0 (5.21).

### 5.29 Distinct cues (15 October 2026)

First of the two Race changes decided in 5.25: the buzzer pitch SDK v1.6 added
(`RequestBuzzerPlay::Note::frequency`, 500-20000 Hz, 0 = default, `reserved` 0).

- **`Cues.hpp`** (pure): a `Cue{beepMs, count, silenceMs, pitchHz}` per event. Beep counts and
  lengths are exactly the old ones (run 1 x 150 ms, station 2 x 150 ms, Roxzone 1 x 80 ms, finish
  1 x 400 ms), so on firmware that predates pitch, which plays every note at its default (SDK
  header), the cues still differ by rhythm. The vibration is untouched.
- **Pitches** are notes of the C scale inside the 1047-8372 Hz range UNA chose for its own zone
  alerts (SDK `490da762`): run C7 2093, station G7 3136, Roxzone C8 4186, finish C6 1047. Roxzone in
  and out sound the same. These are a starting point: **nothing has been heard on a watch**, so
  they may need tuning by ear (one place: `Cues.hpp`).
- `Service::playBuzzerPattern` gained a `pitchHz` argument (silent gap notes stay at 0) and a
  `playCue()` helper; `notifySegment()` and the finish cue use the table.

**Verified:** host tests 104 pass (100 + 4 new `CuesTest`: shapes as the brief's 8.3, Roxzone in/out
alike, four distinct pitches all in range, a corrupt segment type makes no sound). Simulator builds;
a full scripted race through the real service sends the mock buzzer a run at 2093 Hz, a station as two
beeps at 3136 Hz around a silent 0 Hz gap, and the finish at 400 ms and 1047 Hz (the Roxzone cue is
covered by the unit test; the scripted flow has Roxzone off). Not verified: how it sounds, and the
watch build (CI).

### 5.30 The pace plan core (15 October 2026)

Second of the Race changes from 5.25: a time target per segment and how the race stands against it
(F14). **Pure C++, no SDK, host-tested; not yet wired to the service or the screens (next commit).**

**No pacing data is invented.** The brief wants a share table from Jon's results data (D6); none has
been supplied, so both modes take their numbers from the athlete's own last saved race:
- **Last race:** each segment's target is its time in the last race.
- **Target:** the last race's *shape* (each segment's share of its total) scaled so the race
  finishes in the target time (the last segment takes the rounding remainder, so the targets add up
  exactly). A real share table can replace the shape later in one place.

**Matching and availability.**
- Segments match on (type, round), so a Half can use a Full as its plan (Half B takes rounds 5-8).
- A segment the last race lacked has no target (0). Last race needs at least one match.
- Target needs the last race to cover every segment of this race, or the targets could not add up
  to the target time: a Full from a Half, or Roxzone on from a race without it, is unavailable
  (`NoMatch`). A Half from a Full, or Roxzone off from a race with it, is covered.
- Run length: a run's time is scaled by this race's run length over the last race's, so a 500 m sim
  measures against a 1 km race in proportion; stations and Roxzone are never scaled. The saved
  summary now records `run_m`; a summary from before this (no key) reads as 1000 m. The serializer's
  buffer is sized to the file, so the extra key needs no limit change.
- Statuses: Off, Ready, NoLastRace, NoMatch, NoTarget. Anything but Ready leaves the race running
  with no plan.

**Live numbers** are recomputed from the race model's closed segments on every call, so undo, pause
and a split the lockout ignored need no handling of their own (each has a test).
- *Delta* (positive = behind): the sum of (actual - target) over closed segments that have a target,
  plus the time the open segment has run past its own target. It never goes negative inside a
  segment: ahead is credited at the split, not guessed halfway through.
- *Projection*: the active time so far plus the open segment's remaining target plus every later
  target, i.e. where the race ends if the plan is held from here. It is withheld (not understated)
  when any remaining segment has no target, and after the race is over.

**Verified:** host tests 128 pass (104 + 24 new `PacePlanTest`). To prove the tests can fail, four
deliberate bugs were put into `PacePlan.cpp` one at a time (a flipped over-target test, a projection
that dropped the time so far, a Target coverage check weakened, run-length scaling removed): each was
caught by 2 to 6 tests, and the code was restored. Simulator builds; a scripted race through the real
service saves `summary.json` with `"run_m":1000`. Not verified: the screens (not built yet), the watch
build (CI).

### 5.31 The pace plan on the watch (15 October 2026)

Third commit of the Race work from 5.25: the plan (5.30) is wired to settings, the service, and the
screens.

**What it does.**
- **Main menu: a Pace plan row** between Format and Last race. Pressing select cycles Off, Last race,
  Target, Off, skipping any mode the last race cannot support for the chosen format. The hint says
  the mode ("Last race", "Target 1:45") or why it cannot be used ("No saved race", "Doesn't match",
  "No target set"). With nothing saved, Off is the only mode and a press does nothing.
- **Race screen.** With a plan, the total time moves left and the delta sits to its right: amber
  behind (`+0:05`), green ahead (`-0:04`), white within half a second of plan. The segment time turns
  amber once it passes the segment's own target. **No sound**: Jon chose delta on screen only.
  Without a plan the screen is unchanged (checked below).
- **Status face:** "Finish h:mm:ss", the projection, below the battery (it first went where the
  battery icon covers it, found by looking at the screenshot, and moved).
- **Settings:** a Target time row, Off then 1:00 to 4:00 in steps of five minutes (a phone value
  between steps moves up to the next step). The phone sets any minute, as the field `targetFinishMin`
  (0-240), which is back in the manifest and the field table (it was withdrawn in 5.23).
- The plan is chosen on the watch, so `paceMode` lives in the settings file, not AppConfig.

**How it fits together.**
- The service builds the plan at race start from the last *saved* race: `mSummary` is replaced only
  when a race is saved (a discarded race never replaces it). A plan that cannot be built leaves the
  race running with none; a race is never refused.
- The GUI never sees the segments, and it cycles the format without telling the service, so the
  service tells it, in the settings message, whether each mode is usable for **each** format
  (`paceStatus[format][mode]`), refreshed whenever settings change and after a race is saved. The
  row's rules (next mode, wording, target steps) are in a pure header, `PaceMenu.hpp`, so they are
  host-tested.
- `RaceDataUpd` carries the plan's live numbers in fixed fields. **Message sizes**: `SettingsUpd`
  and `RaceDataUpd` grew; the largest is 88 bytes in the simulator build (64-bit header) and 80 on
  the watch (32-bit header) against the 256-byte pool, measured with a probe built for both. Every
  struct is already `static_assert`ed against 256.

**Deviation from the brief, for Jon.** The brief's F14 takes segment shares from a table in the
HybridX results data (D6); none has been supplied, so *Target* uses the shape of the athlete's own
last race. A real share table would replace one function. Nothing is invented.

**Verified.**
- Host tests: 145 pass (100 originally; +4 cues, +24 plan, +5 delta text, +12 menu rules).
- SDK validator on the manifest and field table: 5 fields, schema OK, table matches.
- Simulator, scripted (`docs/experiments/pace_plan_capture.sh [out-dir] [last|target]`: a saved Half
  A of 6 s segments, then a second race against it): the row offers only Off with nothing saved;
  after a save it cycles Off, Last race, Target and shows "Target 0:01" for a 1-minute phone target;
  Target is skipped when no time is set; race 2 starts with "mode 1, status 1" (and "mode 2, status
  1" for Target); the delta is green ahead (-0:04), amber behind (+0:05), the segment time goes amber
  past its target, the status face shows the projection; `pace_mode`, the target and `run_m` are in
  the saved files, and the phone's target survives the values-file write-back.
- No-plan screens unchanged: the existing `capture_screens.sh` flow, compared pixel by pixel with the
  committed captures: 11 of 16 identical. Of the five that differ, the race face differs only in a
  44x26 px patch (the simulated heart rate), the Settings and Last race menus only along the left
  edge (the scroll indicator: one more row), and the Format menu because the new Pace plan row now
  shows beneath it. That script needed one more key press for the extra row and was updated.
- Screens saved in `docs/screens/` (`phase6-pace-*`, `phase4-02b-main-pace`).

**Not verified.** Anything on a watch: how the colours and the crowded centre read at arm's length
mid-effort, and how the pitches (5.29) sound. The delta under a real race with real pauses. CI's
watch build and size. The published store listing still has the 0.1.0 manifest, so the phone shows the
new Target finish field only after a new version is released with this manifest.

**CI, run 141 on `34dcf43`: green.** Both jobs passed: the watch build (every app, ST's toolchain) and
the host tests, including "HybridX Race settings declaration" (the manifest, with the restored
`targetFinishMin`, against the C++ field table), Race's host tests, and the Race store package.
Sizes against run 138 (the Run merge): `watch-apps` 1,812,300 bytes against 1,810,144 (+2,156, a zip
of all the `.uapp` files, so a total; Race is the only app whose code changed, so that is Race's
cost for the cues and the pace plan, about 0.1%); `race-store-zip` 246,063 against 243,774 (+2,289).
Per-app `.uapp` sizes were not compared. Still nothing run on a watch.

### 5.32 Icon recoloured to black (15 October 2026)

The store listing shows the icon on a light grey disc, where the white glyph from
5.19 is barely visible. `Resources/icon_60x60.png` and `icon_30x30.png` are now
black (RGB 0,0,0), with the alpha (shape) unchanged; `icon.png` in the store zip
is the 60x60 copy. This reverses the 5.19 colour choice, at Jon's request.
**Open question:** 5.19 chose white because the watch UI is black; if the watch's
own app list is dark, the black glyph may be faint there. Check on the watch; if so,
the fix is a light tile behind the black X. Icon-only change: no code touched.

### 5.33 Release 1.0.0 (16 October 2026)

Jon asked for v1.0 of Race. `CHANGELOG.md`: "Unreleased" becomes 1.0.0 (the pace plan,
the distinct cue pitches, the black icon, the SDK v1.6.0 build, the manifest fix); the release
commit is tagged `v1.0.0` and `apps-v1.0.0`, as 0.1.0 was (5.30). CI builds the tag with
`--expect-version 1.0.0`, so `race-store-zip` is `HybridXRace-1.0.0.zip` or there is none.
Same App ID (`5C4D6F49335E5E17`), so on the portal this is the app's **Version** tab, **Upload
New**, not a new app (SUBMISSION.md).

**Not run on a watch:** the pace plan, the cue pitches and the new icon (5.21-5.32 say so). The
changelog says so too. The 1.0 number is Jon's call; the first real race with the pace plan is
the test, and a 1.0.1 follows if it finds anything.

### 5.34 Pin moved to sdk-v1.6.2 (26 October 2026)

`UNA_SDK_REF` is now `6bd43f041175b46536da949696ab1b2f0948da8d` (`sdk-v1.6.2`, also tagged
`apps-v1.6.2`), up from `bd04a5b8` (`sdk-v1.6.0`); `sdk-v1.6.1` is `d71d0dc3`, between them. Jon
asked for it on 26 October 2026, saying 1.6.2 had rolled out to all watches (his word; not
checked here). No app code changed. Done the 5.28 way: verified in a scratch checkout of the
tag (LVGL borrowed from the pin: the submodule commit is `85aa60d1` at both) before the pin was
edited.

**What the two releases say.** GitHub release notes headed "Una Watch 1.6.1" and "Una Watch
1.6.2", read through a page-fetch tool that summarises (the API and the Atom feed were blocked),
so the wording is not guaranteed verbatim:
- 1.6.1 (22 October): the optical heart-rate sensor firmware updated; apps free their memory
  sooner when closed.
- 1.6.2 (26 October): large apps such as Run open reliably alongside a large watch face and
  several background services (the face makes room and returns on Back); apps need less memory
  to start; GPS assistance data loads even while a large app is open, so a fix comes faster.

All of that is kernel and sensor firmware, and none of it is visible in the public SDK source.
The notes do not say whether they describe firmware or the SDK: the heading says "Una Watch", the
tag says `sdk-`, and the numbers match. They are the nearest thing to the firmware changelog that
5.21 and 5.24 looked for.

**What changed in the SDK source, 1.6.0 to 1.6.2** (63 files, +2,200 -198, mostly docs,
templates and tests):
- No public header changed. `KERNEL_INTERFACE_VERSION` is 3 and `abi_kernel_map.json` is
  unchanged, so `minKernelVersion` stays 1.4.0 (5.21).
- Simulator sources (10 files: GPS and step simulation, message dispatch, init-list and const
  clean-ups) and `Variant/VariantConfig.cpp` (skips a `.uapp` name too long to form a path). No
  app of ours uses the variant code.
- Build: `cmake/una-app.cmake` and `app_merging.py` copy the `.uapp` to `OUTPUT_PATH` through a
  new `-copy-to` option (a `*.uapp` wildcard failed on Windows), and the GUI merge keys on the
  GUI target existing. 1.6.2 itself is two CI files: a tagged release takes its version from the
  tag.
- Tests and docs: the host `InMemoryFileSystem` fake now refuses what the device refuses (for
  instance a write that would put a file over a directory), `Docs/unit-testing.md`, and
  `Docs/shared-data.md`.
- `Examples/Apps/Running` (RunLVGL) changed only in its TouchGFX makefile and vcxproj, so Run's
  R6a merge is still current.

**Correction to 5.22 and 5.26.** The SharedData documentation (commits `5b82605`..`ee53d24`,
including `Docs/shared-data.md`) is *not* in the v1.6.0 tree; it first appears in 1.6.1. 5.26
quoted it from a later commit than the pin. What it says (`:/Workouts` is read-only to apps) is
unchanged at 1.6.2, so the conclusion stands.

**Verified, 1.6.2 against the old pin** (old pin first, as the baseline; each host build was
checked to reference the intended SDK tree):
- Host tests, nine apps, same counts on both: Race 145, Streak 115, Trail 149, Intervals 113,
  Run 118, Weigh-in 113, Knitting 44, Trail Quest 200, Sauna 115 (1,112 in all), all passing,
  with identical warning counts. The SDK's own host tests (`Tests/Host`) also pass at 1.6.2.
- Simulators, all nine built (Ninja, Debug) on both. Warnings: 45 on the old pin, 4 on 1.6.2,
  all four in SDK files (the JSON stream reader and writer format strings, and
  `WorkoutLibrary.cpp:184`, which 5.28 noted); none in our code. Each ran 12 s under Xvfb with no
  crash or assert.
- Race's pace plan (`pace_plan_capture.sh`, two races) on both: the same 14 screens, nine
  identical and five differing by 180 to 2,100 pixels. The largest (the status face) differs
  only in the wall-clock readout (21:18 against 21:20) and shows the same "Finish 0:00:55"; the
  other four were not looked at by eye. The log messages match apart from LVGL pool byte counts.

**Not done locally:** the watch target (no ST toolchain here; 5.20). It is the one that matters
for this bump, because `una-app.cmake` is what the watch build runs.

**CI, run 223 on `6688539`: green.** Every app built with ST's toolchain on the new pin and the
host-test job passed (2 min 35 s). The `watch-apps` job took 17 min 46 s, of which "Setup build
tools" was 12 min 36 s: a slow apt mirror, ahead of the SDK fetch, so not the pin (the last run
on the old pin took about 5 minutes in all); the build step itself took 3 min 37 s. Artifact
sizes against run 220 (`ab80d07`, the last green run on the old pin): `watch-apps` 2,328,514
bytes against 2,328,514 (a zip of all the `.uapp` files, so a total), `race-store-zip` 246,012
against 246,014, `weighin-store-zip` 196,430 against 196,430, `knitting-store-zip` 132,844
against 132,844, `trailquest-store-zip` 177,567 against 177,567. The same sizes fit the source
diff: nothing a watch app compiles changed (simulator and variant sources only). The archive
hashes differ; I did not unpack them, so per-app `.uapp` sizes and contents were not compared.
The real `una-sdk/` checkout is now at `6bd43f04`, so new sessions follow the pin.

**Still unproven:** nothing here has run on a watch. A watch build that compiles and links says
nothing about how the apps behave on firmware 1.6.2.

**Found along the way**
- A fresh container has neither `libsdl2-dev` nor `xdotool`; the simulators and the capture
  scripts need both (`apt-get install`).
- Where a simulator puts its binary differs by app: Race and Knitting use
  `<simulator>/build/bin`, Streak uses `<build dir>/bin`. Read the app's own `CMakeLists.txt`
  before scripting a run.

## Amendment — Race tells Streak about each saved race (27 October 2026)

Phase 4 (Race) of the HybridX activity link (`hybridx-link/docs/ACTIVITY_LINK.md`).
When a race is saved, Race adds it to `../SharedData/HybridX/act_race.json`, the
file HybridX Streak reads (Streak NOTES, "Activity link"). Race is its only writer.
Nothing about the race, its laps or its `.fit` changes.

- **Where**: `Service::writeActivityLink`, called inside `if (ok)` after
  `mActivityWriter.stop(track)` in `saveRace`, beside `notifyNewActivity()`. So it
  happens only for a race whose `.fit` closed properly. A discarded race
  (`saveRace(true)`) returns before it; so does an app that was never started.
- **The entry**: the start is `mRaceStartUtc`, the time the `.fit` is named from, so
  Streak counts a race once however it finds it. The zone is the offset of
  `mTimeTracker.getLocalTime(mRaceStartUtc)` from UTC. Duration is the active time
  (`track.duration`); heart rate is the laps' own totals; sport is Hybrid (6), which
  Streak reads as its Hybrid kind, as its classifier already does for this folder.
- **Distance is the planned distance of the laps that were recorded** (`track.distanceM`,
  from `RaceModel::distanceM` per lap), not a measured one; a race ended early is
  shorter (the simulator's Half A wrote 5,180 m). Streak ignores distance today.
- **The file**: the old file is read with `SafeFile` (the primary if it decodes, else
  its backup), `HybridXLink::append` adds the race and keeps the newest 16, and
  `SafeFile::write` saves it. A failure is a warning and never affects the save. The
  two 1 KB buffers come from the heap (`new (std::nothrow)`), as Run's do.
- **Code**: `Software/Libs/Link/` is a byte-identical copy of `hybridx-link`'s library
  (change that, then `hybridx-link/Utilities/check-link-copies.sh --sync`; CI checks);
  `libs.cmake` adds it to the service. `Software/Libs/{Header,Sources}/SafeFile.*` is a
  copy of Run's (itself Streak's), in the `Race::SafeFile` namespace: Race had no
  whole-file save before, because its other files go through the SDK's settings classes.
- **Verified**: Race's host tests are unchanged, 145, green. Simulator (a Half, eight
  6 s segments): race 1 wrote `[1793103288,1440,50,5180,150,157,6]`, its start the
  same second as the `.fit`'s name (12:14:48 UTC); race 2 added a second entry, oldest
  first; a race started and discarded from the action menu left the file as it was and
  wrote no `.fit`. An early finish (2 of 8 segments, `completed 0`) wrote `[…,16,2000,…]`
  in an earlier run. Streak's host tests read these bytes as two Hybrid activities
  (134 tests). Watch target compile check 379,912 B (not for a watch), simulator builds,
  no new warnings.
- **Not checked**: anything on a watch; a non-zero zone end to end (the container is
  UTC; the zone maths is covered by the library's host tests).
- **Found along the way**: in the simulator the action menu does not open from the race
  screen until the split's toast has gone (about 2 s), so a script that presses R1 right
  after a split sees nothing happen.

## The Streak line (28 October 2026)

Streak now leaves `../SharedData/HybridX/streak_now.json` each time it saves. After a save, Run,
Race and Trail read it and every app's activity summary, and show "3 of 4 this week" and
"8-week streak" on their Saved screen, worked out by Streak's own rules. The design, its limits
(the streak is left out when only Streak can know it; no line on a treadmill run) and the checks
are in `hybridx-link/docs/ACTIVITY_LINK.md`, "The Streak line". The code is the link library's
`StreakNow` (copied into each app), and `Service::sendStreakLine()` in each app (in Streak,
`Service::saveStreakNow()`).

## UNA's agent tooling and scripted simulator runs: pilot (27 November 2026)

UNA added three things to its SDK: agent skills, scripted headless simulator runs, and watch
automation over USB (`Utilities/Scripts/una_watch/una_watch.py`). Read from the SDK at
`c191c954` (`Docs/agent-skills.md`, `Docs/Simulator.md#scripted-runs`, `Docs/watch-automation.md`)
and `UNAWatch/una-kernel-public`. **The pin is unchanged (`sdk-v1.6.2`, `6bd43f04`); Jon has not
yet decided to move it.**

- **Not in `sdk-v1.7.0`.** The tag `sdk-v1.7.0` has no `AGENTS.md`, `skills/`, `una_watch/` or
  `watch-automation.md`. They are on `main`, 64 commits after `apps-v1.7.0` (`c191c954`, 27 November
  2026). Any bump to use them would be to a commit on `main`, or to the next tag, not to 1.7.0.
- **Pilot (Knitting).** Built unchanged against `c191c954` in a scratch checkout (`libsdl2-dev`
  needed in the container). `knitting/docs/experiments/headless_pilot.txt` is a script: three row
  presses, a 900 ms R1 hold (undo), L1 (new set), a row, an L2 hold. Run from the simulator's
  `build/bin`:
  `SDL_VIDEODRIVER=dummy ./KnittingSimulator --headless --script headless_pilot.txt --out <out> --fs-root <fresh dir>`.
  Result: exit 0 in 7 s, five 240 x 240 PNGs that show the right screens (0, 3, "Row undone" 2,
  set 2, "Hold to reset" after a 400 ms L2 hold, which is shorter than the app's 0.8 s hold). It
  needs no Xvfb, xdotool or ImageMagick. `sim.log` also reports the LVGL pool peak (11208 B
  against 40960 B; a 64-bit build, so it overstates the watch's), and exit code 4 would flag an
  exhausted pool.
- **Not yet checked:** that `gps` and `hr` steps override the simulators' own mocks (Ride, Run,
  Trail, Race); that `--fs-root` and our seeded `Software/Output` files agree; the apps' TouchGFX
  or older simulators (Race's); `una_watch.py` on a real watch (needs the watch on a computer with
  USB, firmware with Developer, Jon's step); `mem` across the family.
- **Watch cautions** (from UNA's doc): Developer (Settings > Device) lets anything on USB drive the
  watch, so switch it off afterwards; injected `hr` and GPS reach the watch's own records;
  `install` restarts the watch; a bad USB unmount can damage the watch's filesystem.
- **Next:** Jon checks the watch's firmware and Developer entry; then the same script on the
  watch, `mem` across the family, and a decision on the pin. Read 5.21-5.28 and 5.34 before it.

## Amendment — Una Watch 1.8.0 reviewed (SDK and kernel); pin not moved (16 December 2026)

Read on 16 December 2026 from the SDK (`sdk-v1.8.0` = `apps-v1.8.0` = `15b0306e`, 13 December, also
`origin/main`) and the kernel (`UNAWatch/una-kernel-public`, `v1.8.0` = `d1cac12`, 14 December), and
from both repositories' GitHub release pages (read through a fetch tool that paraphrases). **The pin is
unchanged (`sdk-v1.6.2`, `6bd43f04`)**: 1.7.0 and 1.8.0 are both new to us. No code changed.

### 5.35 What is and is not new for apps

- **No new kernel API.** `KERNEL_INTERFACE_VERSION` is still 3 and `abi_kernel_map.json` is unchanged,
  so `minKernelVersion` stays 1.4.0 and no new sensor kinds exist (Ride's bike sensors, Velocity and
  Energy's HRV are where they were). Public headers changed are: `RecordingMarker` (below),
  `FirmwareVersion` and `JsonStreamReader` (`strtol` in place of `sscanf`/`atoi`, which the kernel does
  not export, so they linked the toolchain's own C library into the app), `Logger_deinit`,
  `FixedQueue` (a lock in the TouchGFX simulator only), and `lv_conf.h` (the simulator logs a failed
  LVGL allocation).
- **Kernel history** starts at 1.7.0 (the repository was imported then), so 1.6.2 to 1.7.0 is known
  only from the release notes.

**Watch users (release notes).** 1.7.0 (11 November): lift to wake (Settings > Backlight > Gesture),
a backlight timeout of 5, 10 or 15 s, **Sleep mode** (lift to wake off and alerts muted, from the top
menu or a daily schedule), and a lap from the pause menu in every UNA activity. 1.8.0 (15 December):
Track Run (UNA's 400 m track app), Run Alerts (run/walk, pace and heart-rate limits), a Pace face and
lap comparison in Run, more than one paired phone, the clock on the charging screen; fixes: files
damaged on the USB drive, the drive not opening with the cable in at start-up, **heart rate recorded
for up to 10 minutes after the watch came off**, the GPS start-up reference forgotten west and south
of (0, 0).

**Developers.** Developer mode (Settings > Device) and `una_watch.py` (install, kernel update,
screenshots, buttons, sensor injection, `mem`); the glance simulator; scripted and headless simulator
runs; the watch housing view; agent skills (`AGENTS.md`, `skills/`). The store now refuses any manifest
key outside its list (`validate_app_config.py --check`); all seventeen of our manifests pass. Previews
are no longer part of the package: they are added in the portal (our packagers still put a `previews/`
folder in the zip, which 5.31 found harmless).

### 5.36 Found in the 1.8 sources that affects our apps

1. **Lift to wake now belongs to the kernel, and an app's light request overrides it.** Since 1.7
   `Backend::updateLiftToWake()` lights the screen on any wrist motion with the user's timeout,
   unless Gesture is off or Sleep mode is on. `REQUEST_BACKLIGHT_SET` (`Application.cpp`) is
   honoured unconditionally: no check of Gesture or Sleep mode. Every app of ours that lights the
   screen on `WRIST_MOTION` (Race, Run, Trail, Ride, Workout, X Training, Streak and Hybrid Clock)
   therefore lights it even when the wearer has switched lift to wake off or is in Sleep mode.
   Hybrid Clock matters most, because it is on screen all night: its F0b raise light now duplicates
   the kernel's and defeats Sleep mode (outside its own quiet hours). Apps cannot read the Gesture or
   Sleep settings (no API). Options: on firmware 1.7 or later, the face stops asking (the kernel does
   it) and the activity apps keep asking only during a session; and ask UNA for a read of the two
   settings, or for the kernel to gate app requests on Sleep mode.
2. **Stale heart rate in the FIT records.** UNA's examples (`63ab7706`) now drop a reading older than
   10 s and write 0; before, a sensor that went quiet left its last bpm in every record. Ours: Workout,
   Ride and Sauna already age it (`skHrMaxAgeMs`, 5 s). **Run, X Training, Trail and Race do not**
   (`mHrCounter.getCurrent()` straight into the record). A strap that drops at a high heart rate keeps
   counting at that rate in the file, in the session's Edwards TRIMP (the family's training load and
   Streak's form) and in Run's VO2max windows.
3. **Crash recovery and discard** (`fb730c17`, `d348b7cd`): `RecordingMarker::markForDeletion()`. Our
   seven FIT writers (Run, X Training, Trail, Workout, Ride, Race, Sauna) remove the marker, then close
   and delete: a failed delete leaves an unfinished `.fit` in `Activity/` that nothing retries. UNA's
   fix also moves the marker only while no write has failed, creates it at the first checkpoint that
   succeeds, finishes a run that a failed save left before a new one starts, and writes longitude
   +180 as -180 (our `degrees * 2^31 / 180` overflows `int32` there).
4. **Other example fixes** our RunLVGL copies (Run, X Training, Trail) may share: a start the service
   cannot open a file for, a second start over a running activity, the countdown running on after a
   suspend, picker rounding (4.99999 shown as 4.95), the 500-lap cap in the summary file, and saves
   that report failure to the GUI (`391fae4a`, `69d07dfb`, `49f7f59e`, `c5731f38`). Each needs a diff
   against our copy before it is taken.
5. **Time zones more than about 9 hours from UTC are wrong on 1.8.0.** The kernel kept the phone's UTC
   offset in seconds in an `int16_t` (Sydney's +11:00 became -7:12, and the clock jumps 18 h 12 min
   at a GPS fix). It is fixed on the kernel's `main` (`035b90b`, 16 December), **after** 1.8.0. Every
   app of ours that uses the local day (Streak's weeks, X Energy's nights, Hybrid Clock, X Training's
   calendar) is wrong there until the next firmware. The UK is unaffected.
6. **Off-wrist heart rate** (kernel `76aa172`, `da68b99`): the watch's own daily average heart rate now
   reads 0 once the watch is off. It is the kernel's daily health only; the sensor stream that X Energy
   reads is unchanged, and X Energy already judges wear from the arm (Energy NOTES "Off the wrist").

### 5.37 Opportunities

- **Bump the pin to `sdk-v1.8.0`**, done the 5.28/5.34 way (scratch checkout, every app's host tests
  and simulators, then the pin). It brings the JSON reader's smaller binaries, `markForDeletion()`,
  scripted headless runs and the glance simulator. Nothing in our code is known to break.
- **Port the three robustness fixes** (5.36 items 2 and 3, then 4) to the activity apps, with host
  tests, and release them as point releases.
- **Retire the Xvfb, xdotool and ImageMagick capture scripts** for scripted headless runs, and replace
  the five glance mock-ups (`glance_preview.py`) with the real glance simulator. The pilot (above)
  showed the first works; overriding the simulators' own GPS and heart-rate mocks is still unchecked.
- **Developer mode on Jon's watch**: the November plan's step 3 (the same script on the watch, `mem`
  across the family: Sauna's 36 KB LVGL pool, X Training's 56 KB) is now possible. It needs a
  computer with the watch on USB.
- **Sleep mode** is a signal X Energy and Hybrid Clock would use (the wearer's own bedtime), but apps
  cannot read it. Ask UNA, together with the Gesture setting (5.36 item 1).
- **Race and Run Alerts**: UNA's Run now has pace and heart-rate limit alerts and run/walk; X Run is a
  copy of RunLVGL, so re-syncing would bring them (as 5.25 did for 1.6). Track Run overlaps nothing of
  ours.

### 5.38 Pin moved to sdk-v1.8.0 (20 December 2026)

`UNA_SDK_REF` is now `15b0306e50d19e1fd97de60fb482c53af685c1cd` (`sdk-v1.8.0`, also `apps-v1.8.0`),
up from `6bd43f04` (`sdk-v1.6.2`). Jon asked for "the latest SDK" on 20 December 2026. `sdk-v1.8.0`
is the newest tag; `main` is four commits on (`1a27ae89`, 17 December): the experimental
`RR_INTERVAL` sensor type (`8deff079`, `1d284263`; X Energy NOTES "SL6") and two docs commits. The
pin stays on a tag, as 5.28 and 5.34 did; `RR_INTERVAL` has no firmware producer and UNA says not to
ship against it, so nothing is lost by waiting for the tag that carries it. No app code changed.
What 1.8.0 brings and what it means for our apps is 5.35-5.37.

- **ABI:** `KERNEL_INTERFACE_VERSION` is still 3 and `abi_kernel_map.json` is unchanged, so
  `minKernelVersion` stays 1.4.0. The SDK's licence is unchanged (MIT).
- **LVGL:** the submodule is `85aa60d1` at both tags.

**Verified here, against a scratch checkout of the tag** (LVGL borrowed from the pin, as 5.34), before
the pin was edited:
- **The CI's whole host-test job**, its 28 steps run as written (settings declarations, every app's
  host tests, the copy checks), against 1.8.0: all passed. gtest counts: Race 145, Streak 217, Trail
  172, Run 215, Weigh-in 130, Knitting 46, Trail Quest 200, Sauna 119, Ride 114, Workout 125,
  X Training 236, X Energy 128, the link 71, Hybrid Clock 162, the Clock Probe 103, Intervals 113 and
  its probe 8 (2,304 in all). Not run on the old pin in this session; CI's last green run on it is
  the baseline.
- **All 20 simulators built** (Ninja, Debug; libsdl2-dev installed in the container). Warnings: four
  each, all in SDK files (the JSON reader and writer format strings, `WorkoutLibrary.cpp`), the same
  four 5.34 found; Hybrid Clock has one more, its own (`Service.cpp`, a `-Wformat-truncation` on
  ` word=`), not the SDK's.
- **Each simulator ran headless** with 1.8.0's own scripted runs (`--headless --script --fs-root`, a
  fresh empty folder each; a screenshot at 1.5 s, R2, L1, 7 s in all): every one exited 0 (no failed
  step, no exhausted LVGL pool), and the twenty first screens show each app's empty start as
  expected. The capture scripts were not run (they still use Xvfb and xdotool).

**CI, run 50682056833 on `935460a`: green.** Every app built with ST's toolchain on the new pin
(`watch-apps`, 8 min 12 s) and the host-test job passed (4 min 2 s). Artifacts against run 50680640940
(`a5c03d3`, the old pin, the commit before): `watch-apps` 3,854,162 bytes against 4,008,450 (-154 KB).
The activity apps' store zips fell by 17 to 20 KB each (Race 237,794 against 255,809; Run 373,842 against
393,142; Trail, Ride, Workout and X Training likewise), the others by under 1.2 KB. That fits 5.35:
`JsonStreamReader` now calls the kernel's `strtol`, so the toolchain's own `sscanf` is no longer linked
into the app. The `.uapp` files were not unpacked or compared one by one.

**Still unproven:** nothing here has run on a watch. 5.36's findings stand and are separate work
(the stale heart rate in four apps' records; the discard marker; lights on a raise in Sleep mode; the
time-zone bug, which is the kernel's, not this SDK's).
