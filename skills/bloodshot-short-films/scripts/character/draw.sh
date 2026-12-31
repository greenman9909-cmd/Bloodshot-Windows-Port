#!/bin/bash
# draw.sh GLB RIG OUTDIR FRAMES SHOTS : single pictures of a rigged figure, for looking at it. FRAMES like "f20,f110".
# Run it in the folder that holds figure.exe and the ray library wgpu_native.dll, with the variables of docs/fast-path.md set. Give full paths (C:/...).
# Every picture is its own start, so each bakes only its own pose. SPP (32) and SIZE (960x1080) can be set before the call.
export FIGURE_GLB=$1 FIGURE_RIG=$2 FIGURE_SHOTS="$5" BLOODSHOT_SPP=${SPP:-32}; mkdir -p "$3"
for f in ${4//,/ }; do n=${f#f}; s=$(date +%s%N)
  FIGURE_FRAMES=$n:$((n+1)) ./figure.exe --stills "$3" --at f$n --size ${SIZE:-960x1080} --scale 1 > "$3/log" 2>&1 || { grep -v "^trace\|^compute" "$3/log" | tail -2 | cut -c1-300; exit 1; }
  echo "f$n: $(( ($(date +%s%N)-s)/1000000 )) ms"; done
