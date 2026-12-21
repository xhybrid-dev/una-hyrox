# Hybrid Clock 1.1.0: the store listing, paste-ready

For Jon, to copy into the portal. The source of this text, and the checks behind each claim, is
`hybridx-link/docs/STORE_RELEASE.md` ("Hybrid Clock"); keep the two in step. Written 4 December 2026, after Jon wore 0.1.x (0.1.3 is the
last build his logs show, 2 to 5 December: "working really well so far"; the 0.1.4 words WORK IS DONE and WEEK COMPLETE are first on his wrist
in 1.0.0, so look for them in the USB check). Updated for **1.1.0** on 21 December 2026 (F5, Energy on the face; Jon: "the clock and energy
updates are working well").

**App ID** `31E3682E63589904` (the portal's; in the CMake file, the manifest and the simulator). **Tag** `clock-v1.1.0`.
**Package** `HybridClock-1.1.0.zip`, CI's artifact **`clock-store-zip`**.

## What Jon does (Claude's session cannot push tags, and the upload is yours)

0. **X Energy 1.0.1 first** (or the same day): the face's shortfall needs the sleep need that X Energy 1.0.1 writes
   (`x-energy/docs/store/LISTING.md`). With X Energy 1.0.0 the morning row shows readiness and time asleep only.
1. **Make the tag on GitHub.** Open the repository, **Releases**, **Draft a new release**; **Choose a tag**: type `clock-v1.1.0` and choose
   **Create new tag on publish**; **Target**: branch `main`, once this release's pull request is merged (Claude says which commit); **Title**
   "Hybrid Clock 1.1.0"; **Publish release**.
2. **Wait about ten minutes** for *Watch builds* on that tag (the **Actions** tab). On the tag's run page download **clock-store-zip** and, once,
   **watch-apps**.
3. **Check the exact binary on the watch, by USB, once.** On the watch drive open `Apps/HybridClock`, **delete the old `HybridClock_*.uapp`** (keep
   `history.txt`, `face.txt` and `Logs`), copy `HybridClock_1.1.0.uapp` from **watch-apps** in, eject, power-cycle the watch, then Settings, Watch
   Face, Hybrid Clock. Look at it for a minute: the time and date, the rim, (if you have the X apps' files) the headline, and with X Energy the gauge at six o'clock
   (and before 11:00 last night in the bottom row). If anything is
   wrong, stop here and tell Claude.
4. **Upload.** On the portal open the Hybrid Clock listing, its **Version** tab, **Upload New**, choose the **zip itself**
   (`HybridClock-1.1.0.zip`, not its contents), **Release**, **Confirm and Publish**.
5. **Install from the store** through the UNA app on the phone. Before that, remove the USB copy (the `.uapp` only).

## The upload (what goes where)

| Portal | What | From |
|---|---|---|
| The listing's zip (Version tab, Upload New) | `HybridClock-1.1.0.zip` | CI's `clock-store-zip`, from the tag `clock-v1.1.0` |
| Icon and screenshots | inside that zip: `icon.png` and `previews/` (nine 480 x 480 screens) | built by the packager from `Resources/` |
| Listing images (if the portal asks for them) | the square banner first, then the squares | this folder: `01-banner.png` (1080 x 1080; `01-banner-wide.png` is the 1920 x 1080 version, if a banner slot wants it), then `02` to `08` (1080 x 1080: the benefits, the X apps it works with, what it does, and Energy from X Energy) |
| Release notes ("what's new") | the text below | |
| Name, short and long description | the text below | (the name and short description were set when the listing was made: check them against these) |

## Name

Hybrid Clock

## Short description

A HybridX watch face: your training week round the rim, today's X Training session and your form. Best with X Streak, X Training and X Run.

(Unchanged in 1.1.0: it was set when the listing was made, and it still holds.)

## Longer description

Your week, round the time.

- **The week is the rim.** Seven days from Monday, each one none, low or high from your training load, so a long gym session counts as well as a
  hard run. Today wears a white mark, and a teal line just inside is your watch's own movement.
- **The X takes the colon's place** once a session has counted today, as X Streak counts one.
- **One word for what matters.** Today's X Training session and its pace (TEMPO, LONG RUN, and STILL ON from 19:00), REST UP on a rest day, DONE
  after a session, WEEK COMPLETE when your weekly target is met, WORK IS DONE with "Focus on recovery" when your form is well below your fitness,
  ENGINE +1.0 when X Run's VO2max rises, FRESH LEGS, and a countdown in the last week of your plan. With nothing due it shows your week's count
  ("2 OF 4") and where your form stands. It says nothing at night.
- **Form and VO2max** under it: a four-zone form band from X Streak's training load, and your VO2max from X Run with its trend.
- **Your Energy, with X Energy:** a short gauge at six o'clock, filled and coloured by your Energy. Each morning, until 11:00, the bottom row
  shows X Energy's readiness, how long you slept and how far short of your sleep need you were. TIME FOR REST when your Energy is drained.
- **Raise your wrist** and the screen lights for three seconds as the week draws itself in. Not from 22:00 to 06:00 and not on the charger. The
  whole face dims at night.
- **It follows your watch:** 12 or 24 hour time and the date order from your settings, and a word when it is charging or the battery is low.
- **Best with the X family.** It shows what the X apps save on your watch: X Streak, X Training and X Run, and the sessions from X Trail, X Ride,
  X Workout and HybridX Race (not UNA's built-in apps). On its own it is a clean clock with the date and the battery. Nothing leaves your watch.

Choose it in Settings, Watch Face. Made by HybridX.

## What's new in 1.1.0 (release notes, paste-ready)

```
Your Energy on the face, with X Energy.
- A gauge at six o'clock, filled and coloured by your Energy.
- Each morning until 11:00: readiness, how long you slept and your shortfall against your sleep need.
- TIME FOR REST when your Energy is drained.
Without X Energy the face is as before.
```

Needs X Energy 1.0.1 for the shortfall (the steps above, step 0).

## What's new in 1.0.1 (release notes, 11 December 2026)

> The face starts faster: the time is there the moment the face appears.

Tag `clock-v1.0.1` (the steps above, with the new tag); the artifact `clock-store-zip` then holds `HybridClock-1.0.1.zip`.

## What's new in 1.0.0 (release notes)

First release.

- The week round the rim, the blade X for a colon once a session counts, and one word for what matters today.
- Shows today's X Training session, your form (from X Streak) and your VO2max (from X Run), and counts the X family's sessions.
- Lights the screen when you raise your wrist, and dims at night.

## The nine screenshots (in the zip, in this order)

1. `1-plan` Today's X Training session: TEMPO, with its pace
2. `2-status` With nothing due: the week's count and where form stands (2 OF 4, Form +4 steady)
3. `3-done` A session counted: the X for a colon, DONE, 3 of 4 this week
4. `4-week` The week's target met: WEEK COMPLETE
5. `5-engine` X Run's VO2max rose: ENGINE +1.0
6. `6-recovery` Form well below fitness: WORK IS DONE, Focus on recovery
7. `7-night` 22:00 to 06:00: dimmer, and the voice says nothing
8. `8-energy` A morning with X Energy (1.1.0): TEMPO, the gauge nearly full, and "74  6h32  -1h28" in the bottom row
9. `9-rest` Energy drained (1.1.0): TIME FOR REST, "Energy 14, drained", the gauge nearly empty

The listing images (`docs/store/`): `01-banner.png`, then `02` to `07` as in 1.0.0, then `08-your-energy-on-the-face.png` (1.1.0: YOUR
ENERGY ON THE FACE, the morning face).

All are renders of the real face by the simulator (`docs/experiments/store_previews.sh`), from its demo states: the same code, fonts and
colours as the watch, with made-up data.

## Not to claim

- **Battery life**: no figure has been measured for the face over days. Do not say "all day" or compare with other faces.
- That it counts **UNA's built-in apps' sessions** (it does not: only the X family's own summaries), or anything about **Strava or the UNA app**
  (it records no activities).
- **Phone settings**: there are none. `face.txt` (over USB: how hard a day must be, the light) is documented in `x-clock/docs/HYBRID_CLOCK_F2.md`
  but not advertised.
- **Body Battery, stress, illness** or anything medical: the form band and WORK IS DONE are Streak's training load, not a health reading.
- **Sleep tracking by the face**: the face tracks nothing. The gauge, readiness and time asleep are X Energy's figures, shown only when X Energy
  is on the watch and its figures are under 45 minutes old. No "sleep score" and no sleep stages: readiness is X Energy's readiness.
- That TIME FOR REST is advice about health: it is a word from X Energy's Energy, like X Energy's own "Drained".
- That it works **without** the X apps beyond a clock: it shows the date, the battery and the rim only from what the X apps have saved.
- **12 hour time** has been seen in the simulator only (AM/PM sits small under the colon); say nothing about it beyond "follows your settings".
