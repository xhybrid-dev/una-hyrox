# Changelog

All notable changes to X Energy (`x-energy/`) and the X Energy Glance are recorded here. The Energy Probe (`Tools/Probe`) is a
separate app and is not in the store.

The format follows [Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and the project uses
[semantic versioning](https://semver.org/spec/v2.0.0.html).

Releases are tagged `energy-vX.Y.Z`; `Software/cmake/energy-version.cmake` strips the prefix for the SDK's version script. One tag
releases both listings, the app and its glance. The store release: `docs/store/LISTING.md` and `hybridx-link/docs/STORE_RELEASE.md`.

## [Unreleased]

## [1.0.1] - 2026-12-21

Tag `energy-v1.0.1` (Jon's). The app's update; the glance's code is unchanged (its package is rebuilt at 1.0.1 by the same tag,
and its upload is optional).

### Added

- **The sleep need in `energy_now.json`** (the optional `"need"`, in minutes), so Hybrid Clock 1.1.0 can show last night's
  shortfall on a morning. Readers that do not know the key ignore it.

### Changed

- The glance's long description says "Until noon" (it said "Before noon"), as the glance behaves.
- Built on UNA SDK 1.8.0 (from 1.6.2).

## [1.0.0] - 2026-12-11

First store release. It had been worn on Jon's wrist as development builds 0.1.0 (from 5 December 2026, Gates SL2 and SL3).
Untagged builds are now 0.0.0-dev.

### Added

- **Energy, 0 to 100, all day.** It rises while you sleep and rest and falls as you go, faster in harder efforts, and is never
  left at 0 (below 25 every drain slows). One word sums it up: Drained, Low, Balanced, Energised or Fully charged.
- **Sleep, found by itself**, from the arm's stillness and heart rate: when you fell asleep and woke, time asleep against the
  sleep you need (8 hours unless you change it), time awake and wakings, and your sleeping heart rate against your normal.
- **Naps and rest** found in the day, and heart rate raised while you are still.
- **Readiness each morning,** 0 to 100, and what held it back: a short night, sleep debt or a raised sleeping heart rate.
- **Trends:** time asleep, sleeping heart rate, Energy on waking, and how regular your sleep is.
- **A check-in** each morning, optional: how you feel, and what might explain it.
- **Settings:** Battery saver (heart rate one minute in five between 10:00 and 20:00 while you are moving) and the sleep need,
  on the watch and in the phone app.
- **The X family:** X Energy leaves its figures in `energy_now.json`; X Run, X Training, X Trail, X Workout, X Ride and
  HybridX Race save Energy at the start and end of each session and readiness (from their December 2026 releases), and
  X Streak shows Energy and readiness on Your numbers.
- **The X Energy Glance**, its own listing: Energy, its word and the Energy you woke on; until noon, how long you slept and
  this morning's readiness.
- The Charge colourway: the icon and the store images in the HybridX brand.
