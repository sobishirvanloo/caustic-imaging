#!/usr/bin/env bash
# ساخت PDF از HTML راست‌چین با Chromium headless + بررسی خروجی
set -euo pipefail
DIR=$(cd "$(dirname "$0")" && pwd)
CHROME=${CHROME:-/root/.hermes/tools/chromium-1208/chrome-linux64/chrome}
[ -x "$CHROME" ] || { echo "chromium not found; set CHROME=..." >&2; exit 3; }

IN=${1:-scf.html}
OUT=${2:-scf.pdf}
[ -f "$DIR/$IN" ] || { echo "no such html: $IN" >&2; exit 2; }

"$CHROME" --headless --disable-gpu --no-sandbox --no-pdf-header-footer \
  --run-all-compositor-stages-before-draw --virtual-time-budget=60000 \
  --print-to-pdf="$DIR/$OUT" "file://$DIR/$IN" 2>/dev/null

echo "--- $OUT"
pdfinfo "$DIR/$OUT" | grep -E 'Pages|Page size|File size'
echo "--- fonts embedded"
pdffonts "$DIR/$OUT" | head -8
