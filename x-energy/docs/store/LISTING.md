# X Energy 1.0.0: the store listing (draft, for SL5)

For Jon, to copy into the portal once SL5 is done. Drafted 11 December 2026, at Gate SL3, from Jon's request for a
concise description; every claim was checked against the app as it is (NOTES "SL2", "SL3", "Energy's five words").
**Not ready to upload yet**: the package, the brand's icons, the previews and the store images come in SL5, and
Gate SL3's watch tests (Battery saver, the other apps alongside, the UNA app's cards) are still open.

Two listings, each with its own App ID from the portal (11 December 2026):

| Listing | App ID | Needs |
|---|---|---|
| X Energy | `A2D0E516924D45FE` | |
| X Energy Glance | `136B65C77CA54C9A` | X Energy |

## Name

X Energy

## Short description

An all-day Energy score from 0 to 100, with sleep, naps and rest found by themselves and a readiness score each morning. Works with the X apps.

## Longer description

Your energy, all day, with nothing to press.

- **Energy, 0 to 100.** It rises while you sleep and rest, and falls as you go, faster in hard efforts. One word sums it up: Drained, Low, Balanced, Energised or Fully charged.
- **Sleep, found by itself.** When you fell asleep and woke, time asleep against the sleep you need, wakings, and your sleeping heart rate against your normal. Naps and rest count too.
- **Readiness each morning,** 0 to 100, and what held it back: a short night, sleep debt or a raised sleeping heart rate.
- **Trends:** time asleep, sleeping heart rate, Energy on waking, and how regular your sleep is.
- **Across the X family:** X Run, X Training, X Trail, X Workout, X Ride and HybridX Race save your Energy at the start and end of each session, and X Streak shows your Energy and readiness. Add the X Energy Glance to see it at a turn of the wrist.
- Learns your normal over the first three nights. Your data stays on the watch.
- Reads your heart rate all day: expect about a week per charge. Battery saver reads it less often in the day.

A wellness app, not a medical device.

## The glance's listing

**Short description:** Your Energy at a glance: the number, its word and the Energy you woke on. Needs X Energy.

**Longer description:** X Energy's figures on the glances screen: Energy from 0 to 100 with a bar in its colour, and a
line that says where it stands (Drained, Low, Balanced, Energised or Fully charged) and the Energy you woke on. Before
noon it shows how long you slept and this morning's readiness. Needs the X Energy app, which works it all out; the
glance only reads it.

## Checked against the app and the rules

- Never "Body Battery" (Garmin's), never "stress", no sleep stages, nothing diagnosed (X Energy's rules; NOTES "SL1").
- "About a week per charge": Gate SL0 (11 nights, about 7 days instead of 9) and Gate SL2 (about 7.5 days). What Battery
  saver gives is not yet measured, so the listing makes no claim for it.
- "Your data stays on the watch": X Energy writes only its own `Data/` folder and `energy_now.json` in the shared folder,
  which only the X apps read. Nothing syncs (NOTES "Risks", 7).
- The family's names are as the watch shows them (CLAUDE.md, "Names on the watch"): X Run, X Trail, X Ride, X Workout,
  X Streak, X Training, HybridX Race.
