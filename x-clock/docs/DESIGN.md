# Hybrid Clock: look and voice

The face for the UNA Watch, in the HybridX brand (Jon, 2 December 2026: "Hybrid Clock", Space Grotesk for headers).
Code lives in `x-clock/` (as `HybridXRun`'s files kept their names); the shown name is **Hybrid Clock**, the app folder
`HybridClock`, the App ID `31E3682E63589904` (the portal's, 4 December 2026; the development one was `F065DA9CE845FB7A`, md5 of
"HybridClock"). The store release: `docs/store/LISTING.md`. Read `NOTES.md` for the decisions and what has been verified. This page is the design contract.

## The screen (240 x 240 round, 10 frames a second)

```
              MON 30 NOV            the date: Space Grotesk Medium 14, tracked, white (silver at night)
            18 X 42                  the time: Space Grotesk Bold 52; the colon is the HybridX blade X once
                                     a session has counted today (yellow), a colon otherwise
             DONE                    the headline: Anton 24, one or two words: the plan's session, or what a rule says, or the week's count
        3 of 4 this week             the line: Space Grotesk Medium 16 (or today's session from X Training)
        ▬ ▬ ▬▌▬▬ ▬                   the form band: four zones, the marker where form stands
          VO2 50.7 ▂▃▅▆▇            VO2max from X Run, and its trend; on a morning with X Energy, last night
                                     instead: "74  6h32  -1h28" (readiness in its level's colour, time asleep, the shortfall)
            ╰─────╯                  the Energy gauge (X Energy): a 60 degree arc at six o'clock
```

- **The rim is the week**, Monday at twelve o'clock, seven segments with a 3 degree gap. Each day is a **training bar**
  graded by three things at once, so it still reads if the panel's colours blur: **width** (none a 2 px grey hairline, low
  5 px, high 10 px), **brightness** (low dim yellow, high the HybridX yellow) and **length** (the bar fills its segment in
  proportion to the day's score over "high"). Inside it a **teal hairline** is the watch's own all-day movement. **Today**
  wears a white mark outside the rim. A future day with a session planned in X Training shows a brighter hairline.
- **Energy (F5, when X Energy is on the watch and its file is fresh, 45 minutes):** a 4 px arc at six o'clock, radius 93,
  30 degrees either side, a slate track filled from the left in proportion to Energy, in its level's colour (X Energy's
  five: Drained orange, Low amber, Balanced light cyan, Energised cyan, Fully charged green). Charging or off the wrist,
  the track alone. No file, or a stale one: nothing, and the face is as it was without X Energy.
- **The morning row (F5):** from waking until 11:00 (`morning` in face.txt, 7 to 13) or three hours after waking, whichever
  is later, and never after 14:00, the VO2max row gives way to last night: readiness (a bare number in its level's colour:
  "Ready" does not fit beside all three), time asleep and the shortfall against X Energy's sleep need, `-1h28` short or
  `+0h20` over. Without a need in the file, no shortfall; without this morning's readiness, the night alone. The GUI ends it
  by its own clock.
- **Night (22:00 to 06:00):** the time and rim stay and every colour drops one level; no light.
- **Nothing is small:** the smallest text is 14 px, and the brand's rule that yellow is never text on white does not arise
  on black.

## Colours (every one on the watch's grid)

The panel keeps two bits a channel: 0, 85, 170 or 255 (the code writes 0x00, 0x40, 0x80, 0xC0). The brand's yellow
`#FADB5C` lands exactly on (255, 255, 85), the value the family's icons already use. `gui/Palette.hpp` holds them.

| Name | Code | On the panel | Used for |
|---|---|---|---|
| White | 0xC0C0C0 | 255 255 255 | the time, a plan headline |
| Silver | 0x808080 | 170 170 170 | the date, the line, planned hairlines |
| Slate | 0x404040 | 85 85 85 | a day with nothing, inactive form zones |
| Yellow | 0xC0C040 | 255 255 85 | the HybridX yellow: a high day, the X, DONE and week closed |
| Olive | 0x808000 | 170 170 0 | a low day |
| Orange | 0xC04000 | 255 85 0 | ease off |
| Red | 0xC04040 | 255 85 85 | the Engine's heart red |
| Green | 0x40C040 | 85 255 85 | charging |
| Teal | 0x008080 | 0 170 170 | the watch's own movement, the VO2max trend |
| Amber | 0xC08000 | 255 170 0 | Energy Low |
| Light cyan | 0x80C0C0 | 170 255 255 | Energy Balanced |
| Cyan | 0x40C0C0 | 85 255 255 | Energy Energised |

Energy Drained is the orange and Fully charged the green above; the five are X Energy's own (`Theme.hpp`).

Night uses the same colours one level down on each channel (`Palette::dim`).

## Type (generated, committed: `Software/Apps/LVGL-GUI/assets/gen_assets.py`)

The brand's own: Space Grotesk (Bold 700 for the time at 52 px with two pixels less between its digits, Medium 500 for the
lines at 16 and 14, Bold 20 spare) and Anton 24 for the one phrase (32 px in 0.1.0 and 0.1.1; Jon found it distracted from the time, so it is 24, about half the digits' height), as the brand does on its campaigns. The variable Space Grotesk in `hybridx-link/Tools/Brand/fonts/` ships with
Light as its default, so fontTools cuts the static weights, then `lv_font_conv@1.5.3` at 2 bits a pixel with only the
glyphs each face needs (the time carries digits and the colon alone). The blade X is Jon's `x-mark.png` as an A8 image,
tinted when drawn (26 px tall, 35 wide). The time is 52 px, not the 56 the first drawing used, because the text-fit audit
(below) showed the widest times with the X between their digits ("00" and "03") reaching the rim at 56. Fonts are under the SIL Open Font License 1.1 (the licences sit beside the fonts).

## The voice

One headline at most, from the **first rule that fires**. The order is the decision: looking after the watch and the wearer
first, then **what X Training has due today** (Jon, 2 December: the plan said a threshold run and the face said EASE OFF, so
the plan now outranks ease off; the form band still shows the fatigue), then looking after the body, then what you have
earned, then what is left. There is no rule for a missed day, so a miss never gets a word. Where nothing else fires there is
a **status** from whatever data there is, so the face has something to say without X Training (Jon, 2 December). (Built in
F1: `FaceMood`.)

| # | Says | When |
|---|---|---|
| 1 | (silent) | 22:00 to 05:59, and while the watch has no date |
| 2 | CHARGING / LOW BATTERY | on the charger; or 15% or less |
| 3 | n DAYS OUT / RACE DAY | X Training's plan end within 7 days (the line is the day's session if there is one) |
| 4 | the plan's kind (TEMPO, LONG RUN...), or STILL ON | X Training has a session due today and not done (STILL ON from 19:00); the line is its pace |
| 4a | TIME FOR REST | X Energy says Energy is drained (under 20) and the wearer is awake (not asleep or napping), and it is measured (not charging, on the wrist); the line is "Energy 14, drained" (F5) |
| 5 | WORK IS DONE | (Streak calls it ease off; the line says "Focus on recovery") form below -30% of fitness, after the 14-day warm-up, and no plan session due |
| 6 | ENGINE +x.x | X Run's VO2max rose in the last 24 hours |
| 7 | WEEK COMPLETE | this week's target is met (the line says the streak) |
| 8 | DONE | a session counted today (the line says n of the target) |
| 9 | REST UP | X Training has a rest day today (the line names the next session) |
| 10 | n TO GO | no plan, and the sessions left need almost every day left |
| 11 | FRESH LEGS | form above +10% of fitness |
| 12 | FIRST X | a new watch with no sessions yet |
| 13 | **n OF T**, or n THIS WEEK, or n SESSIONS | the status: Streak's count for the week (else the sessions in the apps' own files), and under it where form stands ("Form +3 steady", "Form -18 building", "Learning: day 5 of 14"), or "this week" |

British English throughout. A session counts as Streak counts it (its minimum minutes, and its kind if the goal is one kind).

## Activity level (agreed with Jon, 2 December 2026; adjustable)

A session scores **`max(heart-rate load, minutes x floor)`**, the floor 0 for runs, trail and rides and **1.5 a minute for
X Workout**, because lifting's load is not in the heart rate (Jon's Saturday: 97 minutes at an average of 91 bpm, load 58).
A day is the sum of its sessions. **High is 3.0 x Streak's fitness figure and low 0.25 x** (fitness from `streak_now.json`'s
`lw`, floored at 20 for a new watch), so the bar rises as the wearer gets fitter. At a fitness of 46 that is about 138 points
for high and 11 for low, so any real session shows a bar (the 0.65 x floated on 2 December would have left a 20-minute easy
jog looking like a day off). A low day's bar is never shorter than 12% of its segment. The numbers live in `face.txt` (read at
start and at midnight) until the store phase gives them a phone page: `high = 3.0`, `low = 0.25`, `floor = 1.5`, and the
light's `light = on|off|auto`, `light_ms = 3000`, `quiet = 22-6` (`Core/FaceConfig`).

## The light and the wake

On a lift (`WRIST_MOTION`) the face asks the kernel for the backlight for 3 seconds, as the probe proved on Jon's watch
(F0b): not in the quiet hours, not while charging, not within 10 seconds of the last, and **never while another app is in
front** (the GUI's reports are stale). A lift that did light the screen also plays a short flourish, the rim's seven
segments drawing in. (Built in F2.)

## What fits (the text-fit audit)

`docs/experiments/audit.sh` runs the simulator with the real brand fonts and measures every row the face can show, **pixel by
pixel**, against a safe radius of 98 px from the centre (the movement hairline's inner edge is 100, the bars' 104): all 5,208
dates, every hour and minute with the colon and with the X, every headline and line the voice can say (with every digit in
every place), the VO2 row with eight bars, and the form band. It also checks that each row's text is no wider than its label
box (a wider one is clipped, never wrapped), that the plan's own words cannot leave the disc even when clipped (the headline
and line boxes are held inside it), and that no two rows touch in the worst-case face (12 hour time, the longest date,
headline and line). It exits non-zero on any failure; run it after any change to text, font or layout. The numbers that came
out of it: the time's margin is as little as 1.0 px (minutes "03" with the X), the widest line 175 of 176 px, the date 4.9 px.
Where the plan's pace would make a line longer than 21 characters it is dropped and the session shown alone (`planLine`).

**12 hour time** puts AM/PM, small and silver, under the colon or the X, in the 11 px between the digits and the headline. It
is the tightest part of the face (demo 8 shows it); a 24 hour watch never sees it.

## It must not freeze

The service is sometimes dead for an hour or more after another app has run (the probe's logs), so the GUI keeps its own
clock: the service pushes the local time with seconds, the GUI advances it by the kernel's tick and re-syncs at every push
and resume, and rolls the day over itself (`FaceClock`). Nothing about the time depends on the service being alive. What the
service last said about everything else is aged to that clock before it is drawn (`ViewAge`): the night is the GUI's own
(22:00 to 06:00 silences the voice whatever the view says), today's mark follows its weekday, a new day drops yesterday's
headline, line and X, and a new week clears the rim. If the day has moved on from the view, the GUI asks the service again,
at most every fifteen minutes; a live service answers, a dead one costs nothing.

## Tools

- Every demo state drawn in the simulator: `x-clock/docs/experiments/capture_face.sh [out-dir] [scenario ...]`
  (`HYBRIDCLOCK_DEMO=n`; scenarios in `Libs/Core/Header/Demo.hpp`; it also checks every pixel is on the panel's grid).
- The live face on pretend watches, with the real service and the real file formats (`make_face_family`): 
  `x-clock/docs/experiments/sim_face.sh [scenario] [out-dir]` (eleven scenarios; checks the voice, the light with its quiet
  hours and `light = off`, and the wake flourish; `SIM_TZ` moves the local hour).
- The text-fit audit: `x-clock/docs/experiments/audit.sh`.
- The fonts and the X image: `UNA_SDK=... python3 x-clock/Software/Apps/LVGL-GUI/assets/gen_assets.py`
  (needs `pip install pillow fonttools pypng lz4`, Node).
- The icon: the `clock` entry in `hybridx-link/Tools/Brand/make_icons.py` (graphite disc, the yellow seven-segment ring,
  the white blade X), written to `x-clock/Resources/` and `hybridx-link/docs/brand/icons/clock-1024.png`.
