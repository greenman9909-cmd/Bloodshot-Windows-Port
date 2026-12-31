#!/usr/bin/env bash
# Keep one film's `--session` open between separate shell calls, and record what each call cost.
#   live start <film> [--size WxH]   open it and wait until it answers
#   live do '<json>' ...             send commands in order, print one reply each
#   live reload                      rebuild the film after a source edit, then reopen it
#   live report                      where the time went and which errors came back
#   live stop
set -euo pipefail
root=$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)
dir=$root/target/live
log=$dir/log.tsv
mkdir -p "$dir"
now() { date +%s%3N; }
note() { printf '%s\t%s\t%s\t%s\t%s\n' "$(date +%s)" "$1" "$2" "$3" "${4//$'\t'/ }" >>"$log"; }
running() { [[ -f $dir/pid ]] && kill -0 "$(cat "$dir/pid")" 2>/dev/null; }
answers() { if [[ -f $dir/out ]]; then wc -l <"$dir/out"; else echo 0; fi; }

ask() { # json -> reply on stdout; status 1 when the reply is an error
  running || { echo '{"ok":false,"error":"no live session: run live start <film>"}'; return 1; }
  local before start reply cmd ok=ok
  before=$(answers); start=$(now)
  printf '%s\n' "$1" >>"$dir/in"
  while (( $(answers) <= before )); do
    if ! running; then
      note session 0 error "session ended: $(tail -1 "$dir/err" 2>/dev/null | cut -c1-200)"
      echo '{"ok":false,"error":"the session ended; see target/live/err"}'; return 1
    fi
    sleep 0.03
  done
  reply=$(sed -n "$((before + 1))p" "$dir/out")
  cmd=$(sed -nE 's/.*"cmd" *: *"([a-z_]+)".*/\1/p' <<<"$1")
  [[ $reply == '{"ok":true'* ]] || ok=error
  note "${cmd:-unknown}" "$(( $(now) - start ))" "$ok" "$([[ $ok == ok ]] || cut -c1-240 <<<"$reply")"
  printf '%s\n' "$reply"
  [[ $ok == ok ]]
}

close() {
  if running; then
    printf '{"cmd":"quit"}\n' >>"$dir/in"
    for _ in {1..60}; do running || break; sleep 0.05; done
    # tail notices the closed pipe on its next write.
    printf '\n' >>"$dir/in"
  fi
  rm -f "$dir/pid"
}

open() {
  local film=$1; shift
  local exe=$root/target/$film start
  [[ -x $exe.exe ]] && exe=$exe.exe
  [[ -x $exe ]] || { echo "live: build $film first" >&2; return 1; }
  start=$(now)
  # Run a copy, so a rebuild can replace the original while this one is open.
  cp "$exe" "$dir/film.exe"
  : >"$dir/in"; : >"$dir/out"; : >"$dir/err"
  printf '%s\n' "$film" "$@" >"$dir/args"
  ( cd "$root"
    tail -n +1 -s 0.03 -f "$dir/in" 2>/dev/null |
      { "$dir/film.exe" --session "$@" >"$dir/out" 2>"$dir/err" & echo $! >"$dir/pid"; wait $!; }
  ) </dev/null >/dev/null 2>&1 &
  disown
  for _ in {1..100}; do [[ -s $dir/pid ]] && break; sleep 0.03; done
  ask '{"cmd":"help"}' >/dev/null || return 1
  note open "$(( $(now) - start ))" ok ""
  echo "live: $film is open"
}

report() {
  [[ -s $log ]] || { echo "live: nothing logged yet"; return 0; }
  echo "where the time went (command, calls, total s, mean s, errors)"
  awk -F'\t' '{n[$2]++; t[$2]+=$3; if ($4=="error") e[$2]++}
    END {for (k in n) printf "%-9s %5d %9.1f %8.2f %6d\n",k,n[k],t[k]/1000,t[k]/1000/n[k],e[k]}' "$log" | sort -k3,3 -rn
  echo "errors, most often first"
  awk -F'\t' '$4=="error" {print $2": "$5}' "$log" | sort | uniq -c | sort -rn | head -8
}

case ${1:-} in
  start)
    [[ -n ${2:-} ]] || { echo "usage: live start <film> [--size WxH] [--scale 1]" >&2; exit 2; }
    close; shift; open "$@" ;;
  do)
    shift; (( $# )) || { echo "usage: live do '<json>' ..." >&2; exit 2; }
    status=0; for line; do ask "$line" || status=1; done; exit $status ;;
  reload)
    [[ -s $dir/args ]] || { echo "live: nothing to reload" >&2; exit 1; }
    mapfile -t args <"$dir/args"; begin=$(now)
    if ! "$root/scripts/bloodshot" build "${args[0]}" >"$dir/build" 2>&1; then
      note build "$(( $(now) - begin ))" error "$(grep -m1 -E 'rejected|error' "$dir/build" | cut -c1-240)"
      grep -vE '^\s*$' "$dir/build" | tail -20; exit 1
    fi
    note build "$(( $(now) - begin ))" ok ""
    close; open "${args[@]}" ;;
  report) report ;;
  stop) close; echo "live: closed" ;;
  *) sed -n '2,8p' "${BASH_SOURCE[0]}" | sed 's/^# \{0,1\}//'; exit 2 ;;
esac
