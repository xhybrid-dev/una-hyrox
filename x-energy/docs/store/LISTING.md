# X Energy 1.0.1 and X Energy Glance 1.0.1: the store listings, paste-ready

For Jon, to copy into the portal. Drafted 11 December 2026 at Gate SL3, from Jon's request for a concise description,
and finished at SL5 (NOTES "SL5"). Every claim was checked against the app as it is (NOTES "SL2", "SL3", "Energy's five
words") and against X Energy's wellness rules (the end of this file). The text is in plain-text boxes, ready to paste.
**Upload only after Gate SL5** (`docs/WATCH_TEST.md`, "Gate SL5"): Jon's week with the final build beside the store's
X apps.

| Listing | App ID (the portal's) | Package (CI artifact) | Needs |
|---|---|---|---|
| X Energy | `A2D0E516924D45FE` | `XEnergy-1.0.0.zip` (`energy-store-zip`) | |
| X Energy Glance | `136B65C77CA54C9A` | `XEnergyGlance-1.0.0.zip` (`energy-glance-store-zip`) | X Energy |

One tag, `energy-v1.0.0`, makes both packages.

## The update, 1.0.1 (21 December 2026)

Released 1.0.0 is tagged `energy-v1.0.0` (11 December). **1.0.1** adds one thing for Hybrid Clock 1.1.0: X Energy writes your sleep need
into `energy_now.json`, so the face can show last night's shortfall each morning. Nothing on X Energy's own screens changes.

1. **Tag** `energy-v1.0.1` on GitHub (Releases, Draft a new release, Create new tag on publish; **Target** branch `main` once this release's
   pull request is merged, at the commit Claude names; **Title** "X Energy 1.0.1").
2. **Wait about ten minutes** for *Watch builds* on that tag; download **energy-store-zip** (`XEnergy-1.0.1.zip`). The run fails rather
   than make a package if the version is not 1.0.1.
3. **No USB step is needed:** this is the code you have worn since F5 (21 December). After the store's update installs, look once over USB at
   `SharedData/HybridX/energy_now.json`: it should hold `"need":480` (or your own need, in minutes).
4. **Upload** on the X Energy listing: **Version** tab, **Upload New**, the zip itself, **Release**, **Confirm and Publish**. Release notes:

```
Your sleep need now reaches Hybrid Clock, so the face can show last night's shortfall each morning.
```

5. **The glance:** its code is the same as 1.0.0. The tag also makes `XEnergyGlance-1.0.1.zip` (**energy-glance-store-zip**), whose only
   change is the long description ("Until noon" for "Before noon"). Uploading it is optional; if you do, release notes: `Wording only.`

Do this before, or on the same day as, Hybrid Clock 1.1.0 (`x-clock/docs/store/LISTING.md`). The store images and screenshots are
unchanged. The steps below are 1.0.0's, kept for the record.

## What Jon does (Claude's session cannot push tags, and the upload is yours)

1. **Gate SL5 first** (`docs/WATCH_TEST.md`).
2. **Make the tag on GitHub.** Open the repository, **Releases**, **Draft a new release**; **Choose a tag**: type
   `energy-v1.0.0` and choose **Create new tag on publish**; **Target**: branch `claude/trusting-knuth-wwpbda`, at its
   newest commit (Claude says which commit); **Title** "X Energy 1.0.0"; **Publish release**.
3. **Wait about ten minutes** for *Watch builds* on that tag (the **Actions** tab). On the tag's run page download
   **energy-store-zip** and **energy-glance-store-zip**. The run fails, rather than make a package, if the version is not
   1.0.0 or an App ID is a development one.
4. **Upload the app first**, then the glance (it needs the app). For each listing on the portal: its **Version** tab,
   **Upload New**, choose the **zip itself** (not its contents), **Release**, **Confirm and Publish**. Paste the name,
   descriptions and release notes below, and add the listing images.
5. **Move your own watch to the store's install**, once the store has approved them:
   - over USB, copy `Apps/XEnergy/Data` to the computer, then delete the folders `Apps/XEnergy` and `Apps/XEnergyGlance`
     (two copies of X Energy would both start at boot and both write `energy_now.json`);
   - install X Energy and its glance from the store, through the UNA app on the phone;
   - over USB, copy the `Data` folder into `Apps/A2D0E516924D45FE/`, then restart the watch. Without it X Energy learns
     again for three nights.

## The upload (what goes where)

| Portal | X Energy | X Energy Glance |
|---|---|---|
| The listing's zip (Version tab, Upload New) | `XEnergy-1.0.0.zip` | `XEnergyGlance-1.0.0.zip` |
| Icon and screenshots | inside the zip: `icon.png` and `previews/` (eight 480 × 480 screens) | inside the zip: `icon.png` and `previews/` (four) |
| Listing images, all 1080 × 1080 | `docs/store/`: `01-banner.png` first, then `02` to `06` | `docs/store/glance/`: `01-banner.png` first, then `02` to `04` |
| A wide image, if a slot wants one | `docs/store/01-banner-wide.png` (1920 × 1080) | `docs/store/glance/01-banner-wide.png` |
| Name, short and long description, release notes | below | below |

---

# X Energy

## Name

```
X Energy
```

## Short description (143 characters)

```
An all-day Energy score from 0 to 100, with sleep, naps and rest found by themselves and a readiness score each morning. Works with the X apps.
```

## Long description

```
Your energy, all day, with nothing to press.

- Energy, 0 to 100. It rises while you sleep and rest, and falls as you go, faster in hard efforts. One word sums it up: Drained, Low, Balanced, Energised or Fully charged.
- Sleep, found by itself. When you fell asleep and woke, time asleep against the sleep you need, wakings, and your sleeping heart rate against your normal. Naps and rest count too.
- Readiness each morning, 0 to 100, and what held it back: a short night, sleep debt or a raised sleeping heart rate.
- Trends: time asleep, sleeping heart rate, Energy on waking, and how regular your sleep is.
- A morning check-in, if you want one: how you feel, and what might explain it.
- Works with the X family. X Run, X Training, X Trail, X Workout, X Ride and HybridX Race save your Energy at the start and end of each session, and X Streak shows your Energy and readiness. Add the X Energy Glance to see it on the glances screen.

It learns your normal over the first three nights. It reads your heart rate all day: expect about a week per charge, and Battery saver reads it less often in the day. Your data stays on the watch.

A wellness app, not a medical device. Made by HybridX.
```

## Release notes (1.0.1)

```
Your sleep need now reaches Hybrid Clock, so the face can show last night's shortfall each morning.
```

## Release notes (1.0.0)

```
First release.
- An all-day Energy score, sleep and naps found by themselves, and readiness each morning.
- Trends, a morning check-in, and Battery saver.
- Works with the X apps: your Energy in each session, and in X Streak.
```

## The eight screenshots (in the zip, in this order)

1. `1-energy` Home: Energy 71, Energised, the day so far, readiness 57
2. `2-last-night` Last night: time asleep against the need, the times, readiness
3. `3-sleep` The night's detail: time awake, wakings, efficiency, Energy from bed to waking, the week's sleep debt
4. `4-today` Today: Energy since waking, resting heart rate against normal, naps, rest and raised heart rate
5. `5-asleep` Trends: time asleep across the week, against the need
6. `6-waking` Trends: Energy on waking
7. `7-feel` The morning check-in
8. `8-settings` Settings: Battery saver and the sleep need

They are the app on Jon's own week, whose nights were short of 8 hours ("3h 06m short of need"): real, not staged.

## The listing images (`docs/store/`, in this order)

1. `01-banner.png` X ENERGY: "Your energy, all day." (square; `01-banner-wide.png` is the wide one)
2. `02-energy-all-day.png` ENERGY, ALL DAY
3. `03-sleep-found-by-itself.png` SLEEP, FOUND BY ITSELF
4. `04-ready-each-morning.png` READY EACH MORNING
5. `05-your-trends.png` YOUR TRENDS
6. `06-works-with-your-x-apps.png` WORKS WITH YOUR X APPS: which apps save your Energy, X Streak, and the glance

---

# X Energy Glance

## Name

```
X Energy Glance
```

## Short description (89 characters)

```
Your Energy at a glance: the number, its word and the Energy you woke on. Needs X Energy.
```

## Long description

```
X Energy's figures on the glances screen: Energy from 0 to 100 with a bar in its colour, and a line that says where it stands (Drained, Low, Balanced, Energised or Fully charged) and the Energy you woke on. Until noon it shows how long you slept and this morning's readiness.

Needs the X Energy app, which works it all out; the glance only reads it. Made by HybridX.
```

## Release notes (1.0.0)

```
First release.
```

## The four screenshots (in the zip, in this order)

1. `1-morning` Until noon: Energy 81, slept 5h59, readiness 63
2. `2-afternoon` Energy 68, Energised, woke on 81
3. `3-evening` Energy 42, Balanced
4. `4-learning` The first nights: learning, night 2 of 3

## The listing images (`docs/store/glance/`, in this order)

1. `01-banner.png` X ENERGY GLANCE: "Your Energy, at a glance." (square; `01-banner-wide.png` is the wide one)
2. `02-your-energy-at-a-glance.png` YOUR ENERGY, AT A GLANCE
3. `03-how-you-slept.png` HOW YOU SLEPT
4. `04-needs-x-energy.png` NEEDS X ENERGY

---

## Checked against the app and the rules

- Never "Body Battery" (Garmin's), never "stress", no sleep stages, nothing diagnosed (X Energy's rules; NOTES "SL1").
- "About a week per charge": Gate SL0 (11 nights, about 7 days instead of 9) and Gate SL2 (about 7.5 days). What Battery
  saver gives is not yet measured, so the listing makes no claim for it beyond "less often".
- "Your data stays on the watch": X Energy writes only its own `Data/` folder and `energy_now.json` in the shared folder,
  which only the X apps read. Nothing syncs (NOTES "Risks", 7).
- The check-in is optional and asks how you feel and what might explain it (NOTES "SL2"; the screen is `7-feel`).
- The family's names are as the watch shows them (CLAUDE.md, "Names on the watch"): X Run, X Trail, X Ride, X Workout,
  X Streak, X Training, HybridX Race.
- The short descriptions are the manifests' (the app's `Resources/app-manifest.json` adds "A wellness app, not a medical
  device."); the glance's manifest carries its long description.
