# Changelog

All notable changes to Hybrid Clock (the watch face, `x-clock/`) are recorded here. The Clock Probe (`Tools/Probe`) is a separate app and is
not in the store.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[semantic versioning](https://semver.org/spec/v2.0.0.html).

Releases are tagged `clock-vX.Y.Z`; `Software/cmake/clock-version.cmake` strips the prefix for the SDK's version script. The store release:
`hybridx-link/docs/STORE_RELEASE.md` and `docs/store/LISTING.md`.

## [Unreleased]

## [1.1.0] - 2026-12-21

Tag `clock-v1.1.0` (Jon's). Gate F5 passed on Jon's wrist with X Energy (21 December 2026: "working well").

### Added

- **Energy from X Energy** (when it is on the watch): a short gauge at six o'clock, filled and coloured by Energy's five
  levels; the track alone while charging or off the wrist. Nothing at all without X Energy, or when its figures are more
  than 45 minutes old.
- **Last night, on a morning:** from waking until 11:00 (or three hours after waking; never after 14:00) the VO2max row
  shows readiness, time asleep and the shortfall against your sleep need ("74  6h32  -1h28"). `morning = 9` in face.txt
  moves the hour (7 to 13).
- **TIME FOR REST** when Energy is drained (under 20) and you are awake, after X Training's session for the day and
  before WORK IS DONE.

### Needs

- X Energy 1.0.1, which writes the sleep need into its file; with X Energy 1.0.0 the morning row has no shortfall.

## [1.0.1] - 2026-12-11

### Changed

- **The face loads faster.** It reads the watch's clock itself the moment it starts, as UNA's own faces do, so the time is
  drawn on the first frame rather than "--:--" until the service answers. The service sends the time before anything else,
  reads the family's files once on a start (it read them twice), and no longer saves its history in the first minute
  (NOTES "Loading faster").

## [1.0.0] - 2026-12-04

First store release. It had been worn on the wrist as development builds 0.1.0, 0.1.1 and 0.1.3 (2 to 5 December 2026); the 0.1.4 wording (WORK IS DONE,
WEEK COMPLETE) is first on the wrist in this release.

### Added

- **The week round the rim**: Monday at twelve o'clock, seven days, each none, low or high from the day's training load (the heart-rate load, with
  a floor for gym sessions, against X Streak's fitness figure), a teal hairline of the watch's own movement, and a white mark for today.
- **The time in Space Grotesk**, with the HybridX blade X in the colon's place once a session has counted today; 12 or 24 hour time and the date
  order from the watch's settings.
- **One word for what matters**, in Anton, from the first rule that fires: night (silent), charging or low battery, a race countdown, today's X Training
  session and its pace (STILL ON from 19:00), WORK IS DONE with "Focus on recovery" (form well below fitness), ENGINE +x.x (X Run's VO2max rose),
  WEEK COMPLETE, DONE, REST UP, n TO GO, FRESH LEGS, FIRST X, and a status with the week's count and form ("2 OF 4", "Form +4 steady").
- **A form band** (four zones, from X Streak's training load) and **VO2max** from X Run with its trend.
- **Raise your wrist** and the screen lights for three seconds as the week draws in; not from 22:00 to 06:00, not on the charger.
- **Night**: from 22:00 every colour drops a level and the voice is silent.
- The face keeps its own clock, so the time stays right when its service stops after another app has run.
- `face.txt` over USB sets how hard a day must be, the light and the quiet hours (not advertised in the store listing).
