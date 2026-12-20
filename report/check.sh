#!/bin/sh
set -eu
cd "$(dirname "$0")"
sh buildpaper.sh
if grep -E 'Overfull|Missing character|undefined|LaTeX Font Warning' build/main.log; then exit 1; fi
pdftoppm -scale-to 1160 -png build/main.pdf build/page
