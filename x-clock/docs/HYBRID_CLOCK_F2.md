# Hybrid Clock 0.1.4: Gate F2, step by step

> **Superseded on 4 December 2026 by the store release, 1.0.0** (`docs/store/LISTING.md`: the tag, the USB check, the upload). This page stays for
> the wear-test history and for `face.txt`.

## What changed in 0.1.4 (2 December, late)

- **EASE OFF is now WORK IS DONE**, with the line **Focus on recovery** under it (same trigger: Streak's form below -30% of fitness and no
  plan session due; the form band's orange zone is unchanged). **WEEK CLOSED is now WEEK COMPLETE.** Older notes below still say EASE OFF
  and WEEK CLOSED.
- The version is **0.1.4**: delete the earlier `HybridClock_0.1.x.uapp` from `Apps/HybridClock` and copy the new file in.

## What changed in 0.1.3 (2 December, late)

- **BANKED is now DONE** (Jon: did not like the word): the headline after a session has counted today, with "n of 4 this week" under it.
  It is one word in one place, so say if you want another ("LOGGED", "IN", "TICKED OFF", "SESSION IN"...).
- The version is **0.1.3**: delete the earlier `HybridClock_0.1.x.uapp` from `Apps/HybridClock` and copy the new file in.

## What changed in 0.1.2 (your feedback, 2 December evening)

- **The headline is smaller**: Anton 24 instead of 32, about half the height of the digits, so the time is what the eye goes to. The time and
  the X sit 3 px lower and the headline 6 px lower, so there is more air round the time. If it is now too small, tell me "bigger" (26 or 28 is
  one number to change); if still too loud, I can also dim it from white to silver.
- **The date is white** (it was silver; silver at night, where it was nearly black).
- The version is **0.1.2**: delete `HybridClock_0.1.1.uapp` (or 0.1.0) from `Apps/HybridClock` and copy the new file in.

## What changed in 0.1.1 (from your photos, 2 December)

- **X Training's session now comes first.** The face said EASE OFF on a day the plan said TEMPO, because ease off (form well below
  fitness) outranked the plan. Now **a session due today in X Training is the headline** (TEMPO, LONG RUN, STILL ON after 19:00)
  with its pace under it, whatever your form. The form band under it still shows where form stands (the orange left zone is "ease
  off"), and EASE OFF speaks only when no plan session is due (no plan, a rest day, or the session done).
- **A status when nothing else fires**, so there is something to read without X Training: the week's count, big (**2 OF 4**), and under
  it where form stands (**Form +4 steady**, **Form -18 building**, or **Learning: day 5 of 14**). Without Streak it counts the sessions
  in the apps' own files (**3 SESSIONS**). It is still silent at night and while the watch has no date.
- **The rectangles on first load.** I can see two causes and have fixed both; I cannot tell from the photo which it was. (1) The time's
  font had no hyphen, so the "--:--" the face shows before the service has told it the time was drawn as empty boxes: it now draws
  "--:--". (2) The service gave up if the face had not come up within 5 seconds of it starting, and a first, cold load of the 220 KB
  app can take longer: the service quit and the face was left with nothing until you chose it again. The wait is now 20 seconds from
  when the service is ready, and the face asks the service for its data every 2 seconds until it has it. If you still have it, the
  first load's `Logs/face_events.csv` has the answer: a line `stop,no GUI` near the start means it was (2).
- **The log now says what form is**: each `read` line has `fit=`, `fat=` and `form=` in whole points, the numbers to compare with
  Streak's Training load screen.
- (That version was 0.1.1.)

---

**What this is.** The face itself, in the HybridX brand: the week round the rim, the time with the blade X for a colon once a
session has counted, one word that speaks only when something is worth saying, a form band and your VO2max. It is **version
0.1.0 and a development build** (not for the store yet). The Clock Probe stays on the watch; you can switch back to it any
time. Nothing here writes outside the face's own folder.

**What I need from you**: wear it for a few days, send a few photos, and the log file. The questions are at the end.

---

## Step 1: get the file

1. When the build for branch `claude/brave-cannon-bjrzzn` has finished on GitHub (Actions, **watch-builds**), open it and
   download the artifact **watch-apps**. Unzip it. Inside is **`HybridClock_0.1.4.uapp`**. Use only this GitHub-built copy:
   anything I build in my container is a compile check and never goes on a watch.

## Step 2: put it on the watch

1. Connect the watch by USB and wait for its drive to appear.
2. On the drive, open **`Apps`**. Create a folder named exactly **`HybridClock`** (the probe's is `ClockProbe`).
3. If you installed an earlier version, **delete its `HybridClock_0.1.x.uapp` from that folder first**, then copy `HybridClock_0.1.4.uapp` into it.
4. Disconnect, and power the watch off and on, as you did for the probe.

## Step 3: choose it

1. On the watch: **Settings, Watch Face, Hybrid Clock**.
2. The face should draw at once. If the screen stays on another face, choose it again.

To go back: Settings, Watch Face, and pick the Clock Probe or any other face. Nothing is lost: the face's own files
(`history.txt`, `Logs/`) stay in `Apps/HybridClock/`.

---

## Step 4: look at it (the first five minutes)

Hold the watch the way you wear it, in daylight and then indoors. Take **a photo of the whole face** in each. Look for:

- **The time and the date are right.** (It keeps its own clock: it should stay right even right after an X Training or X Workout
  session, which is when the probe's service used to disappear for an hour.)
- **The rim is the week**, Monday at twelve o'clock. A day with a session has a bar: **yellow and thick = a high day, dim yellow and
  thinner = a low day, a thin grey line = none**. The white arc outside the rim is today. The teal line just inside is the watch's
  own movement. Can you tell the three apart at a glance, at arm's length? If you cannot, say which two blur.
- **The colon turns into the blade X** once a session has counted today (as Streak counts one: at least its minimum minutes).
- **The headline** is the plan's session when X Training has one due (TEMPO, LONG RUN, STILL ON...), else the first rule that
  fires (WORK IS DONE, ENGINE +1.0, WEEK COMPLETE, DONE, REST UP, FRESH LEGS, CHARGING...), else the week's status (2 OF 4). It says
  nothing only at night.
- **The small print**: the date, the line under the headline, "VO2 50.7" and the form band. Is Space Grotesk at that size easy to
  read on the real panel? This is the one thing I cannot judge from the simulator.
- **Colours**: the first photo of the probe had a blue-violet cast. Does yellow look like HybridX yellow, or greenish?

## Step 5: try these (each takes a minute)

1. **Raise your wrist** with the screen dark. It should light for about 3 seconds, and the week's bars should **draw in, one day
   after another**, as it comes on. It will not light between 22:00 and 06:00, on the charger, or less than 10 seconds after the
   last time.
2. **Put it on the charger.** It should say **CHARGING** in green (and not at night).
3. **Do a short activity** (a 10-minute X Run, X Workout or X Training session) **and save it**. Return to the face. The X should have
   replaced the colon, and it should say **DONE** with "n of 4 this week" (or WEEK COMPLETE if that was the last one). Is the time
   still right?
4. **Wait for 19:00** on a day when X Training has a session you have not done: it should say **STILL ON**.

## Step 6: change the settings (optional)

Put a text file called **`face.txt`** in `Apps/HybridClock/` (the folder the app lives in). One setting a line; anything else is
ignored, and a bad value keeps that setting's default. It is read at midnight and when the face starts.

```
high = 3.0      a day is "high" at this many times your fitness figure from Streak (1.0 to 10.0)
low = 0.25      ... and "low" from this many times (0.05 up to just under high)
floor = 1.5     points a minute that a gym session counts at least (X Workout), because the heart rate understates it
light = on      on, off or auto (auto: on for an odd day, as the probe did)
light_ms = 3000 how long a raise lights the screen, 1000 to 10000
quiet = 22-6    the hours with no light (equal numbers mean none)
```

---

## Step 7: send it back

After a few days:

1. Connect the watch by USB (this stops the face cleanly) and copy the folder **`Apps/HybridClock/Logs`** to your computer.
   The file that matters is **`face_events.csv`**: every start and stop with the reason, each read of the family's files, each
   light decision, and **what the face said and when** (the `view` lines). It is capped and rotated, so it stays small.
2. Send it to me with your photos, and the answers below.

---

## Questions for you

1. **Looks**: is the face right? Is anything hard to read or too small? Photos help most.
2. **The three levels** on the rim: can you tell none, low and high apart at a glance?
3. **The voice**: are the words yours? Tell me "blunter" or "more Hyrox" (or which word you hate) and I change the words, not the
   structure. The order of the rules is the decision: looking after the watch and you first (night, battery, a race), then what
   X Training has due today, then ease off, then what you have earned (engine, week closed, done), then rest and sessions to go,
   and last the week's status. There is no rule for a missed day. **Is WORK IS DONE (the old EASE OFF) right when it does speak?** Compare it with Streak's
   Training load screen (its form number and word) and tell me if they differ; the `read` lines in the log give the face's numbers.
4. **12 or 24 hour?** The 12 hour layout puts AM/PM small under the colon, in the tightest spot on the face. If your watch is
   24 hour, ignore this; if it is 12 hour, tell me how it looks.
5. **Battery over three days**, with the light on every raise: is it acceptable? (The probe measured the wrist subscription at
   about +0.04 mA; each light is 3 seconds of backlight.) If not, set `light = auto` or `off` and tell me.
6. **The time after an X Training or X Workout session**: right, or did it ever freeze or jump?

## Changes you did not ask for (tell me if you disagree)

- **"Low" is 0.25 x your fitness, not the 0.65 x I floated.** At your fitness of about 46 that is about 11 points rather than 30,
  so a 20-minute easy jog shows a short bar instead of looking like a day off. `low = 0.65` in `face.txt` puts it back.
- **The face lights on every raise** (the probe alternated days to measure the battery).
- **"A session counted today"** (the X, DONE) is Streak's own test, so a 5-minute walk does not light it.
- **EASE OFF no longer beats the plan** (0.1.1, from your photo), and the face always has a status by day.
- **ENGINE +x.x** uses the time X Run's last run ended, not when the file was last written (opening X Run rewrites the file).
- **The time is 52 px**, smaller than the first drawing's 56: at 56 the widest times with the X between the digits reached the
  rim (the text-fit audit found it).

## Not done yet (on purpose)

The store listing and its images, a real App ID from the portal, and a phone settings page for the activity level and the light
(`face.txt` is the stand-in). Those come after you have worn it.

## What was checked here, and what was not

Checked: 153 host tests for the face's logic (every voice rule and its order, the grades, the clock, midnight, the history, the
files) and the 103 probe tests; the service on pretend watches in the real file formats, eleven scenarios, with the light, the quiet
hours and the flourish; a pixel-by-pixel text-fit audit with the real fonts; every capture on the panel's four-level grid; the
build links for the watch (222 KB). **Not checked, and only the watch can say**: how it reads on the real panel, the colours, the
battery over days, the lift's feel, and that the service and the face survive every other app's sessions.
