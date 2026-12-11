# X Energy 1.0.0: the store listing

For Jon, to copy into the portal. Drafted 11 December 2026 at Gate SL3, from Jon's request for a concise description,
and finished at SL5 (NOTES "SL5"). Every claim was checked against the app as it is (NOTES "SL2", "SL3", "Energy's five
words") and against X Energy's wellness rules (below). **Upload only after Gate SL5** (`docs/WATCH_TEST.md`, "Gate SL5"):
Jon's week with the final build alongside the store's X apps.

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
- **Across the X family:** X Run, X Training, X Trail, X Workout, X Ride and HybridX Race save your Energy at the start and end of each session, and X Streak shows your Energy and readiness. Add the X Energy Glance to see it on the glances screen.
- Learns your normal over the first three nights. Your data stays on the watch.
- Reads your heart rate all day: expect about a week per charge. Battery saver reads it less often in the day.

A wellness app, not a medical device.

## The glance's listing

**Short description:** Your Energy at a glance: the number, its word and the Energy you woke on. Needs X Energy.

**Longer description:** X Energy's figures on the glances screen: Energy from 0 to 100 with a bar in its colour, and a
line that says where it stands (Drained, Low, Balanced, Energised or Fully charged) and the Energy you woke on. Before
noon it shows how long you slept and this morning's readiness. Needs the X Energy app, which works it all out; the
glance only reads it.

## What goes in each listing

Both zips come from CI on the tag `energy-v1.0.0` (`Utilities/pack-store-zip.sh`, and `--glance`): artifacts
`energy-store-zip` (`XEnergy-1.0.0.zip`) and `energy-glance-store-zip` (`XEnergyGlance-1.0.0.zip`). Each holds the
`.uapp`, the manifest (its description is the short description above, the glance's the longer one), the icon and the
previews.

**X Energy:**
- icon: `Resources/icon_60x60.png` (the Charge colourway: a crescent moon and a bolt on lime; the 1024 px master is
  `hybridx-link/docs/brand/icons/energy-1024.png`);
- previews, in this order (`Resources/previews/`, from `docs/experiments/store_previews.sh`): 1 Energy (Home),
  2 Last night, 3 the night's detail, 4 Today, 5 Time asleep, 6 Energy on waking, 7 the check-in, 8 Settings;
- store images (`docs/store/`): `01-banner.png` (1920 × 1080) first, then the five cards: Energy all day, Sleep found
  by itself, Ready each morning, Your trends, Works with your X apps.

**X Energy Glance:**
- icon: `Resources/Glance/icon_60x60.png` (the glyph reversed onto night black);
- previews (`Resources/Glance/previews/`, from `glance_preview.py --store`): 1 the morning (slept, readiness),
  2 the afternoon (Energised), 3 the evening (Balanced), 4 learning (night 2 of 3);
- store images (`docs/store/glance/`): the banner, then three cards.

The previews are the app on Jon's own probe week, so the nights are short against an 8-hour need ("3h 06m short of
need"): real, not staged.

## Jon's steps on release day

1. **Gate SL5 first** (`docs/WATCH_TEST.md`).
2. **Tag** `energy-v1.0.0` on the branch's newest commit, in GitHub Releases (this session may not push tags). CI then
   builds both zips with `--expect-version 1.0.0`, which refuses a stale build or a development App ID.
3. **Upload the app first**, then the glance, which needs it: X Energy (`A2D0E516924D45FE`), then X Energy Glance
   (`136B65C77CA54C9A`). Paste the name, descriptions and images from this file.
4. **On your own watch**, once the store has approved them, move from the USB install to the store's:
   - over USB, copy `Apps/XEnergy/Data` to the computer, then delete the folder `Apps/XEnergy` (two copies would
     both start at boot and both write `energy_now.json`);
   - install X Energy and its glance from the store;
   - over USB, copy the `Data` folder into `Apps/A2D0E516924D45FE/`, then restart the watch. Without it X Energy
     learns again for three nights.

## Checked against the app and the rules

- Never "Body Battery" (Garmin's), never "stress", no sleep stages, nothing diagnosed (X Energy's rules; NOTES "SL1").
- "About a week per charge": Gate SL0 (11 nights, about 7 days instead of 9) and Gate SL2 (about 7.5 days). What Battery
  saver gives is not yet measured, so the listing makes no claim for it.
- "Your data stays on the watch": X Energy writes only its own `Data/` folder and `energy_now.json` in the shared folder,
  which only the X apps read. Nothing syncs (NOTES "Risks", 7).
- The family's names are as the watch shows them (CLAUDE.md, "Names on the watch"): X Run, X Trail, X Ride, X Workout,
  X Streak, X Training, HybridX Race.
