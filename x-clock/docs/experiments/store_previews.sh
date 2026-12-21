#!/bin/bash
#
# The store previews for Hybrid Clock: nine simulator screens, 480x480, into Resources/previews/ (the folder
# pack-store-zip.sh puts in the zip). They are the face's demo states (Libs/Core/Header/Demo.hpp), drawn by the real
# GUI code and fonts (capture_face.sh), so they are the same every time. In the order the store shows them:
#
#  1-plan       demo 3  today's session from X Training: TEMPO, with its pace
#  2-status     demo 9  with nothing due: the week's count and where form stands (2 OF 4, Form +4 steady)
#  3-done       demo 0  a session counted: the X for a colon, DONE, 3 of 4 this week
#  4-week       demo 7  the week's target met: WEEK COMPLETE
#  5-engine     demo 4  X Run's VO2max rose: ENGINE +1.0
#  6-recovery   demo 2  form well below fitness: WORK IS DONE, Focus on recovery
#  7-night      demo 1  22:00 to 06:00: dimmer, and the voice says nothing
#  8-energy     demo 10 with X Energy, a morning: the Energy gauge, and last night (readiness, time asleep, shortfall) (1.1.0)
#  9-rest       demo 11 with X Energy, Energy drained: TIME FOR REST (1.1.0)
#
# Look at the previews again before committing them (a change to the face changes them). The release:
# hybridx-link/docs/STORE_RELEASE.md. Needs the simulator built, Xvfb, xdotool and ImageMagick.
#
# Usage:  UNA_SDK=/path/to/una-sdk ./store_previews.sh
set -eu
HERE=$(cd "$(dirname "$0")" && pwd)
REPO=$(cd "$HERE/../.." && pwd)
OUT="$REPO/Resources/previews"
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT
"$HERE/capture_face.sh" "$TMP" 3 9 0 7 4 2 1 10 11 | grep -E "FAIL|FATAL" && exit 1
mkdir -p "$OUT"
rm -f "$OUT"/*.png
n=0
for pair in 3:1-plan 9:2-status 0:3-done 7:4-week 4:5-engine 2:6-recovery 1:7-night 10:8-energy 11:9-rest; do
    demo=${pair%%:*}
    name=${pair#*:}
    python3 - "$TMP/f2-demo$demo.png" "$OUT/$name.png" <<'PY'
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("RGB")
if im.size != (480, 480):
    im = im.resize((480, 480), Image.LANCZOS)
im.save(sys.argv[2])
PY
    echo "  $name.png  <- demo $demo"
    n=$((n + 1))
done
echo "$n previews in $OUT"
