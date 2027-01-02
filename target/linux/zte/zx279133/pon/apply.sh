#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base="${PON_BASE:-$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)}"
conf="${PON_CONF:-/flash/rw/pon.conf}"
sock="${PON_SOCKET:-/ram/zte-pond.sock}"
pidfile=/ram/zte-pond.pid
action="${1:-apply}"
log=/ram/pon-apply.log
: > "$log"

pon_dev=""
for p in /sys/bus/platform/drivers/zx279133-pon/*/net/*; do
  [ -d "$p" ] && { pon_dev="${p##*/}"; break; }
done

if [ "$action" = "retrain" ]; then
  [ -x "$base/zte-ponctl" ] || { echo "missing zte-ponctl" > "$log"; exit 1; }
  "$base/zte-ponctl" -c "$conf" -s "$sock" reregister >>"$log" 2>&1
  exit 0
fi

if [ "$action" = "restart_agent" ]; then
  exec "$base/start.sh"
fi

enabled="$(sed -n "s/^[[:space:]]*option[[:space:]]\{1,\}enabled[[:space:]]\{1,\}['\"]\{0,1\}\([^'\"[:space:]]*\)['\"]\{0,1\}.*/\1/p" "$conf" 2>/dev/null | head -n 1)"
mode="$(sed -n "s/^[[:space:]]*option[[:space:]]\{1,\}mode[[:space:]]\{1,\}['\"]\{0,1\}\([^'\"[:space:]]*\)['\"]\{0,1\}.*/\1/p" "$conf" 2>/dev/null | head -n 1)"

if [ "${enabled:-0}" = "0" ] || [ -z "$mode" ] || [ "$mode" = "disabled" ]; then
  [ -n "$pon_dev" ] && ip link set dev "$pon_dev" down >/dev/null 2>&1 || :
  if [ -x "$base/zte-ponctl" ]; then
    "$base/zte-ponctl" -c "$conf" -s "$sock" stop >>"$log" 2>&1 || :
  fi
else
  if [ -x "$base/zte-ponctl" ]; then
    "$base/zte-ponctl" -c "$conf" -s "$sock" apply --reinit >>"$log" 2>&1
  fi
  [ -x "$base/zte-pon-calibrate" ] && "$base/zte-pon-calibrate" >/ram/zte-pon-calibrate.log 2>&1 || :
  [ -n "$pon_dev" ] && ip link set dev "$pon_dev" up >/dev/null 2>&1 || :
fi

if [ -s "$pidfile" ]; then
  read -r pid < "$pidfile" || pid=
  case "$pid" in ''|*[!0-9]*) ;; *)
    if kill -0 "$pid" 2>/dev/null; then
      kill -HUP "$pid" 2>/dev/null && exit 0 || :
    fi
    ;;
  esac
fi
exec "$base/start.sh"
