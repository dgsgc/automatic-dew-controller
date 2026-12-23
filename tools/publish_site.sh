#!/bin/bash
# Copy the Automatic Dew Controller (ADC) pages into the public site repo:
#   docs/home/  -> https://astroimagingtools.com/automatic-dew-controller/        (what it does)
#   docs/guide/ -> https://astroimagingtools.com/automatic-dew-controller/build/  (build guide, wiring page, installer, release firmware)
#   tools/publish_site.sh      then commit and push in the site repo
# Only the pages, their images and the release firmware go: not the .md guides or anything else.
set -euo pipefail
cd "$(dirname "$0")/.."
SITE="${SITE:-../astro-guiding-monitor/public/dgsgc.github.io}"
DEST="$SITE/automatic-dew-controller"
[ -d "$SITE/.git" ] || { echo "Site repo not found at $SITE"; exit 1; }
if grep -rqaF -- "$HOME" docs/home docs/guide/index.html docs/guide/wifi-usb.js docs/guide/wiring docs/guide/img docs/guide/firmware docs/guide/case; then echo "A home folder path is in the pages: not copied"; exit 1; fi
mkdir -p "$DEST/build"
rsync -a --delete --exclude '.DS_Store' --exclude 'build/' docs/home/ "$DEST/"
rsync -a --delete --exclude '.DS_Store' docs/guide/index.html docs/guide/wifi-usb.js docs/guide/wiring docs/guide/img docs/guide/firmware docs/guide/case "$DEST/build/"

echo "Copied to $DEST and $DEST/build"
