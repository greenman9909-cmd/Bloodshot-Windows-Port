#!/bin/bash
# clip.sh GLB RIG OUTDIR FRAMES SHOTS [BATCH] : every picture of a figure film, then OUTDIR.mp4 (24 pictures a second)
# Same folder and variables as draw.sh. Works in batches of 12, because each batch bakes only its own poses. Skips finished pictures. SPP is 48.
export FIGURE_GLB=$1 FIGURE_RIG=$2 FIGURE_SHOTS="$5" BLOODSHOT_SPP=${SPP:-48}; n=${6:-12}; mkdir -p "$3"; s=$(date +%s)
for ((a=0;a<$4;a+=n)); do at=""; for ((i=a;i<a+n&&i<$4;i++)); do [ -s "$3/f$i.png" ] || at="$at,f$i"; done; [ -z "$at" ] && continue
  FIGURE_FRAMES=$a:$((a+n)) ./figure.exe --stills "$3" --at ${at#,} --size 1920x1080 --scale 1 >> "$3/log" 2>&1 || { tail -2 "$3/log" | cut -c1-300; exit 1; }; echo "$((a+n)) of $4, $(( $(date +%s)-s )) s"; done
ffmpeg -v error -y -framerate 24 -i "$3/f%d.png" -c:v libx264 -crf 15 -preset slow -pix_fmt yuv420p -movflags +faststart "$3.mp4" && echo "done, $(( $(date +%s)-s )) s"
