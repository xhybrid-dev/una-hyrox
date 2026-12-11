# X Energy on the watch: Gate SL2, step by step

X Energy is the full app. It works out on the watch what the Energy Probe only recorded:
- your **Energy** (0 to 100, all day);
- each **night**: when you fell asleep and woke, time asleep, wakings, and your sleeping heart rate;
- each morning's **readiness**;
- **naps**, **rest**, and raised heart rate at rest;
- over the week: **trends**, how **regular** your sleep is, and **sleep debt**.

It runs by itself from the moment the watch starts, even when you never open it.

The test is **two weeks on the wrist**. It answers six questions (the end of this page). Your
`Data/` folder then becomes the next set of tests, as the probe week did (`NOTES.md`, "SL2").

---

## What you need

- The watch, its USB cable and a computer.
- A note on your phone for anything that looks wrong (step 4).
- Your Garmin on the other wrist on some nights, if you can. It helps, but it is not needed.

## Step 1: remove the Energy Probe

The probe and X Energy are both loggers that run all the time. Only one should run.

1. Connect the watch by USB and wait for its drive to appear.
2. If the probe has recorded nights since you last sent its logs, copy `Apps/EnergyProbe/Logs` to
   the computer first.
3. Delete the folder **`Apps/EnergyProbe`**.
4. Leave the watch connected for step 2.

## Step 2: install X Energy

1. On GitHub, open the repository and choose the **Actions** tab.
2. Pick the newest **Watch builds** run with a green tick on the branch
   `claude/trusting-knuth-wwpbda`.
3. At the bottom of the run page, under **Artifacts**, download **watch-apps** and unzip it.
   Inside is `XEnergy_0.1.0.uapp`. Only use this GitHub-built copy.
4. On the watch drive, open `Apps/`, create a folder named exactly **`XEnergy`**, and copy the
   `.uapp` into it.
5. Eject the drive **safely** and unplug.
6. **Power the watch off and on again.** X Energy starts itself when the watch starts.

## Step 3: check it is recording

Open **X Energy** from the app list. It opens on **Energy**.

**The buttons:**
- **L1** and **L2** turn between Energy, Last night and Today.
- **R1** opens (on Energy, the menu; on Last night, the detail; on Today, the list).
- **R2** goes back. On Energy it closes the screen.

Closing the screen does **not** stop the recording.

Within a minute or two, Energy should show a number with "Awake" above it. Until then it says
"First minute soon". For the first three nights the screens say "Learning: night 1 of 3": it is
learning your normal heart rate, and finds naps and rest only after that.

## Step 4: each morning (a minute)

1. Open X Energy. **Energy** shows your number, and until noon this morning's **Readiness** with what
   held it back (for example "Sleep debt").
2. Press **L1** for **Last night**:
   - Are the times right, from memory? It shows when you fell asleep, not when you went to bed.
   - Is the time asleep about right?
   - Until about 100 minutes after you wake it says "so far", because the night can still change.
3. Press **R1** for the detail. **L1/L2** turn its two pages.
4. A phone note **only if something looks wrong**. For example: "Tue: says asleep 23:10, it was
   nearer 00:30", or "Energy 30 at lunch, felt fine". Short is fine.

**During the day,** look whenever you like:
- **Today** shows Energy since waking, low to high, and your resting heart rate against normal.
  It also shows any naps, rest and raised heart rate at rest; **R1** lists them.
- **Did you nap?** Note roughly when, so we can check it was found.

## Step 5: the menu (R1 on Energy)

- **Trends:** time asleep over 7 nights, your night heart rate, Energy on waking, and Regularity
  (regularity index, bed and wake times, how much they vary, sleep debt). **L1/L2** turn the pages.
- **Check-in** (optional, as often as you like): how you feel, from Very stressed to Calm, then
  anything else (Caffeine, Alcohol, Late meal, Unwell), then **Save**. It shows on Today. It does not
  change your Energy yet: it is there to compare with Energy later.
- **Settings:**
  - **Battery saver** (step 6).
  - **Sleep need** (8 hours to start; L1 and L2 change it by 15 minutes, R1 saves).
  - **About.**

## Step 6: the two weeks

- **Week 1: Battery saver off.** Charge the watch when you normally would.
- **Week 2: Battery saver on for at least three days.**
  - By day (10:00 to 20:00) heart rate is then read one minute in five.
  - It stays on every second while you are still, so naps and rest are still found.
  - The app logs the battery each hour, so there is nothing to note. Just tell me which days it was on.
- **Once, with X Energy running,** open **X Training, HybridX Race and X Run**, start a session in
  each and discard it. Do they open and record normally? X Energy takes some of the watch's memory,
  and this checks the other apps still fit.
- **Your normal runs** with X Run or X Training, as usual. Energy should drop during a hard run.
- **Charging:** Energy shows "Charging" and holds its number until the watch is back on your wrist.
- **If the watch restarts** (an app update, a reset), nothing to do. X Energy starts again by itself
  and should lose 5 minutes at most. Tell me roughly when, if you notice.

## Step 7: what to send back

After two weeks (or sooner, if something is clearly wrong):

1. Connect the watch by USB.
2. Copy the whole folder **`Apps/XEnergy/Data`** to the computer and send it to me. It holds:
   - `minutes.bin`: every minute of the last ten days;
   - `state.bin`: what the app knows (your normals, the last 28 nights and days);
   - `nights.csv` and `days.csv`: one line a night and a day;
   - `checkins.csv`: your check-ins;
   - `events.csv`: starts and stops, settles, the battery each hour, Battery saver.
3. Your phone notes, and which days Battery saver was on.
4. From your Garmin, for any nights you wore it: sleep times, and resting heart rate. Screenshots
   are fine.

The folder is read back through the same core (`energy_replay --data`), and every night becomes a test.

## The six questions (Gate SL2)

1. **Nights:** is each night found, with plausible times?
2. **Energy:** does its day match how you felt?
3. **Battery:** how many days a charge, with Battery saver off and on?
4. **The other apps:** do X Training, HybridX Race and X Run still open and record?
5. **Restarts:** after a restart, is 5 minutes or less missing?
6. **The screens:** do they read well on the wrist? Anything too small, unclear, or worded oddly?

## Gate SL3: Energy across the family (from 11 December 2026)

SL3 adds a glance, Energy in the X apps' activities, and Energy in Streak (NOTES "SL3"). Energy
now never sits at 0: a long day ends at about 10.

1. **Install**, from the newest green **Watch builds** run on `claude/trusting-knuth-wwpbda` (as
   Step 2). Connect the watch by USB, then:

   | What | File in watch-apps | Folder on the watch |
   |---|---|---|
   | X Energy (copy over the old one; keep `Data/`) | `XEnergy_0.1.0.uapp` | `Apps/XEnergy/` |
   | Its glance (new) | `XEnergyGlance_0.1.0.uapp` | `Apps/XEnergyGlance/` |
   | X Streak, and each X app you will use | `HybridXStreak_*.uapp`, `HybridXRun_*.uapp`, ... | their own folders, as `hybridx-link/docs/FAMILY_WATCH_TEST.md` step 5 |

   If you are not sure which folder a store app is in, skip that app rather than guess. Eject
   safely, **power the watch off and on**, and add **X Energy** to the glances screen.
2. **The glance:**
   - in the morning, before noon: **"Energy 81"** with a bar, then **"Slept 5h59, ready 63"**;
   - later in the day: Energy's level and your waking, **"Energised, woke 81"** (the words: Drained,
     Low, Balanced, Energised, Fully charged; "Fully charged" stands alone; Charging and Off the wrist
     say so instead);
   - after X Energy has been stopped for 45 minutes (on the charger, say): Energy in grey, then
     **"At 14:05"**.

   Photograph each, and check that the text sits inside the face.
3. **An activity in each X app you use** (a few minutes each is enough). Once it has synced, the
   UNA app should show three new cards: **Energy start**, **Energy end** and **Readiness**. Energy
   end should be at or below Energy start after anything hard. Each app must open, record and save
   as before while X Energy runs. If the cards are missing, send that activity's `.fit` (in the
   app's `Activity/` folder) and `Apps/SharedData/HybridX/energy_now.json`.
4. **Streak, Your numbers:** an **Energy** row ("68 · energised") and, in the morning, a
   **Readiness** row ("63 · short night"). With X Energy stopped for 45 minutes, Energy reads
   "Open X Energy" (amber when the row is not the highlighted one).
5. **Battery saver:** switch it on (Menu, Settings) for three or four days, and note the days a charge.
6. **Send back:** the photos, the `Data/` folder (as Step 7), and which days Battery saver was on.

**The six questions (Gate SL3):**

1. **The glance:** does it read right through a morning and a day?
2. **The cards:** do Energy start, Energy end and Readiness appear in the UNA app, with figures
   that make sense?
3. **Streak:** do the Energy and Readiness rows match X Energy's own screen?
4. **The other apps:** do they still open, record and save while X Energy runs?
5. **Battery saver:** how many days a charge, with it on?
6. **Bedtime:** does a long, hard day now end at about 5 to 15?

## Gate SL5: the final build beside the store's X apps (from 11 December 2026)

SL5 makes X Energy ready for the store (NOTES "SL5"): the brand's icon (a crescent moon and a bolt on lime), the
store packages and the listing. The app itself is SL3's, so this week is Gate SL3's questions (above) answered
with the build that will go to the store, beside the X apps you now have from the store.

1. **Install**, from the newest green **Watch builds** run on `claude/trusting-knuth-wwpbda`, over USB. Only
   X Energy and its glance: keep the store's X apps and X Streak as they are.

   | What | File in watch-apps | Folder on the watch |
   |---|---|---|
   | X Energy (copy over the old one; keep `Data/`) | `XEnergy_0.0.0-dev.uapp` | `Apps/XEnergy/` |
   | Its glance (copy over the old one) | `XEnergyGlance_0.0.0-dev.uapp` | `Apps/XEnergyGlance/` |

   Delete the old `XEnergy_0.1.0.uapp` and `XEnergyGlance_0.1.0.uapp` from those folders first, so each holds one
   `.uapp`. Untagged builds are now called 0.0.0-dev; the store's will be 1.0.0, built from the same code. Eject
   safely and **power the watch off and on**.
2. **The icon:** X Energy's new icon in the app list (a crescent moon and a bolt on a lime disc), at both sizes.
3. **Gate SL3's steps 2 to 5** (above): the glance through a day, an activity in each store X app you use and its
   three cards in the UNA app, Streak's Your numbers, Battery saver for three or four days.
4. **Send back** the answers to Gate SL3's six questions, the photos, and the `Data/` folder.

**When it passes:** tag `energy-v1.0.0` and upload, as `docs/store/LISTING.md`, "Jon's steps on release day". That
includes moving from this USB install to the store's: copy `Apps/XEnergy/Data` off, delete `Apps/XEnergy` and
`Apps/XEnergyGlance`, install both from the store, and copy `Data` into `Apps/A2D0E516924D45FE/`.

## Removing it

Over USB, delete the folder `Apps/XEnergy` (copy `Data` first), then restart the watch.

X Energy is a wellness app, not a medical device.
