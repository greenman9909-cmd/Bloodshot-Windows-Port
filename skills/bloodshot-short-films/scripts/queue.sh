#!/bin/bash
# queue.sh JOBS OUT : renders the jobs in JOBS (lines: NAME FROM TO BLOCK) with NAME.exe, into OUT/NAME/f0.png ...
# Run it in Git Bash, in the folder with the .exe files. Finished pictures are skipped, so it can be stopped and started again.
# Loading a big scene takes a while. So jobs of the same film that follow each other share one start, up to BLOCK pictures.
export BLOODSHOT_DENOISE=${BLOODSHOT_DENOISE:-oidn} BLOODSHOT_SPP=${BLOODSHOT_SPP:-24}; J=$1; O=$2; S=${SIZE:-1920x1080}; bad=0
[ -f "$J" ] && [ -n "$O" ] || { echo "use: queue.sh JOBS OUT"; exit 2; }
while :; do l=""; F=""; c=0; M=0
  while read -r N A Z B; do [ -z "$N" ] && continue; [ -n "$F" ] && [ "$N" != "$F" ] && break
    for ((i=A;i<Z;i++)); do [ -s "$O/$N/f$i.png" ] && continue; [ -z "$F" ] && { F=$N; M=${B:-120}; first=$i; }; [ $c -ge $M ] && break 2
      case "$l," in *",f$i,"*) ;; *) l+=",f$i"; last=$i; c=$((c+1));; esac; done
  done < "$J"
  [ -z "$F" ] && { echo "$(date +%T) ALL DONE"; exit 0; }
  mkdir -p "$O/$F"; s=$(date +%s)
  ./$F.exe --stills "$O/$F" --at ${l:1} --size $S --scale 1 >/dev/null 2>"$O/$F/err.txt" || { bad=$((bad+1)); echo "$F f$first failed: $(grep -h error "$O/$F/err.txt" | cut -c1-160 | head -1)"; [ $bad -gt 5 ] && { echo STOPPED; exit 1; }; sleep 5; }
  echo "$(date +%T) $F f$first..f$last, $c pictures, $(( $(date +%s)-s )) s"
done
