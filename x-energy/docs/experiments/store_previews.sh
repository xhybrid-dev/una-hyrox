#!/bin/bash
#
# The store previews for X Energy: 8 simulator screens, 480x480, into Resources/previews/ (the folder
# pack-store-zip.sh puts in the zip), as X Training's (hybridx-training/docs/experiments/store_previews.sh).
# They are copied from the app's screen captures in docs/screens/ (capture_screens.sh, four pretend watches
# from Jon's probe week), chosen by eye: a capture's key presses can drift with the machine's load, so a file
# name is only approximately what it shows, and a capture is looked at before it is committed. The previews,
# in the order the store shows them:
#
#  1-energy      (sl2-01-home-morning.png)  Energy 71, Energised, the day's line and readiness 57
#  2-last-night  (sl2-02-night.png)         last night: time asleep against the need, the window, readiness
#  3-sleep       (sl2-03-night-sleep.png)   the night's detail: awake, wakings, efficiency, Energy, debt
#  4-today       (sl2-05-today.png)         today: Energy since waking, resting heart rate, naps and rest
#  5-asleep      (sl2-09-trends-sleep.png)  Trends: time asleep, a week against the need
#  6-waking      (sl2-11-trends-waking.png) Trends: Energy on waking
#  7-feel        (sl2-14-checkin-good.png)  the morning check-in
#  8-settings    (sl2-19-settings.png)      Settings: Battery saver and the sleep need
#
# The glance's four previews come from docs/experiments/glance_preview.py --store Resources/Glance/previews.
#
# --recapture first re-runs capture_screens.sh (about 4 minutes; Xvfb, xdotool, ImageMagick, libfaketime and
# the simulator built) into docs/screens. Look at the previews again before committing them. The release:
# docs/store/LISTING.md and hybridx-link/docs/STORE_RELEASE.md.
#
# Usage:  UNA_SDK=/path/to/una-sdk ./store_previews.sh [--recapture]
set -u
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
SCREENS="$REPO/docs/screens"
OUT="$REPO/Resources/previews"
rc=0
if [ "${1:-}" = "--recapture" ]; then
    echo "Re-running capture_screens.sh into docs/screens (look at its screens before keeping them)..."
    "$HERE/capture_screens.sh" "$SCREENS" || rc=1
fi
# pick <file under docs/screens> <preview name>: the bare screen at 480x480 (the watch's 240 at 2x), as the
# other apps' previews are. capture_screens.sh puts the screen in the middle of a 520x520 bezel (a ring on grey),
# so the middle 480 is cut out again and everything outside the round display (radius 240) is made black.
pick() {
    local f="$SCREENS/$1"
    if [ ! -f "$f" ]; then echo "  FAIL: docs/screens has no $1" >&2; rc=1; return; fi
    python3 - "$f" "$OUT/$2.png" <<'PY'
import sys
from PIL import Image, ImageDraw
im = Image.open(sys.argv[1]).convert("RGB")
if im.size == (520, 520):
    im = im.crop((20, 20, 500, 500))
    mask = Image.new("L", im.size, 0)
    ImageDraw.Draw(mask).ellipse([0, 0, 479, 479], fill=255)
    im = Image.composite(im, Image.new("RGB", im.size, (0, 0, 0)), mask)
if im.size != (480, 480):
    sys.exit("  %s is %dx%d, not a 520 capture or a 480 screen" % (sys.argv[1], im.width, im.height))
im.save(sys.argv[2])
PY
    echo "  $2.png  <- $1"
}
mkdir -p "$OUT"
rm -f "$OUT"/*.png
pick sl2-01-home-morning.png 1-energy
pick sl2-02-night.png 2-last-night
pick sl2-03-night-sleep.png 3-sleep
pick sl2-05-today.png 4-today
pick sl2-09-trends-sleep.png 5-asleep
pick sl2-11-trends-waking.png 6-waking
pick sl2-14-checkin-good.png 7-feel
pick sl2-19-settings.png 8-settings
exit $rc
