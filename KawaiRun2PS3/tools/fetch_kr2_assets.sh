#!/usr/bin/env bash
set -euo pipefail
# Optional helper: fetch official Kawairun 2 HD audio tracks for PS3 HDD
# Place into /dev_hdd0/game/KR2P00001/USRDIR/music/
OUT_DIR="${1:-./music_assets}"
mkdir -p "$OUT_DIR"
BASE="https://kawairun2.puzzlebest.tech/play/assets/swf/sounds"
for f in kr1-forest-hd.wav kr1-graveyard-hd.wav kr1-snow-hd.wav; do
  echo "Downloading $f..."
  curl -sSL -o "$OUT_DIR/$f" "$BASE/$f"
done
ls -lh "$OUT_DIR"
