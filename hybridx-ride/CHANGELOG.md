# Changelog

All notable changes to HybridX Ride are recorded here.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and
the project uses [semantic versioning](https://semver.org/spec/v2.0.0.html).

Releases are tagged `ride-vX.Y.Z`; `Software/cmake/ride-version.cmake` strips the
prefix for the SDK's version script. The store release of the Streak family:
`hybridx-link/docs/STORE_RELEASE.md`.

## [Unreleased]

## [1.1.1] - 2026-12-13

### Fixed

- After an auto-pause, the ride's times went to 99:59:59, the calories to 99999 and the lap average
  to 0.0 km/h: each auto-resume added about 49.7 days of riding (NOTES section 7). The saved file and
  the training load sent to X Streak were wrong in the same way. Distance and climb were right.

## [1.1.0] - 2026-12-11

### Added

- X Energy's figures in the saved file (X Energy NOTES "SL3"): Energy at the start and the end and this morning's readiness, as the session's developer fields `energy_start`, `energy_end` and `readiness` (whole points; left empty when X Energy is not running). The UNA app should show each as a card.
- **Form after a save**: with X Streak installed (a version that leaves its training load,
  Streak NOTES "S10"), the Saved screen says where your form now stands, under the session's load
  ("Form -18, building"), worked out by Streak's own model. Not while Streak is still learning
  (its first two weeks).

## [1.0.1] - 2026-11-16

### Changed

- The activity link has a sixth slot, X Training's (`act_training.json`): the Streak line after a
  save also counts X Training's runs. Nothing else changes.

## [1.0.0] - 2026-11-09

The first store release. On the watch the app list calls it **X Ride**
(project name HybridX Ride; its folder stays `HybridXRide`).

### Added

- **Outdoor rides** with GPS speed, distance and climb (the barometer), and heart rate:
  saved as a cycling activity that syncs to the UNA app and Strava.
- **Auto-pause** outdoors (the SDK Cycling example's detector), on by default: it pauses when
  you stop and starts again as you ride off, with one buzz and two.
- **Auto laps** by time (1 to 30 minutes) or, outdoors, by distance (1 to 25 km).
- **Indoor rides** on the turbo with heart rate and time, free or as **Intervals** (work, rest
  and rounds) or **Tabata** (8 x 20 s / 10 s), each step a lap with a countdown and buzzes.
- **Heart rate from a strap**, when one is paired in the watch's settings.
- **The family:** each saved ride is counted by X Streak, with its training load; the Saved
  screen shows the Streak line and "Load N".
