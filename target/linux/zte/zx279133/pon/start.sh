#!/bin/sh
set -eu
export PATH=/pckg/option/bin:/bin:/sbin
base=${PON_BASE:-/flash/onutik/pon}
conf=${PON_CONF:-/flash/rw/pon.conf}
sock=${PON_SOCKET:-/ram/zte-pond.sock}
pidfile=/ram/zte-pond.pid
mkdir -p /ram /flash/rw
[ -e /dev/zte-pon ] || [ -d /sys/bus/platform/drivers/zx279133-pon ] || exit 0
[ -r "$conf" ] || { install -m 0600 "$base/pon.conf.default" "$conf" 2>/dev/null || :; }
[ -x "$base/zte-pon-calibrate" ] && "$base/zte-pon-calibrate" >/ram/zte-pon-calibrate.log 2>&1 || :
[ -x "$base/zte-pond" ] || exit 0
if [ -s "$pidfile" ]; then
  read -r pid < "$pidfile" || pid=
  case "$pid" in ''|*[!0-9]*) ;; *) kill -0 "$pid" 2>/dev/null && kill "$pid" 2>/dev/null || : ;; esac
fi
rm -f "$sock"
setsid "$base/zte-pond" -c "$conf" -d /dev/zte-pon -s "$sock" </dev/null >/ram/zte-pond.log 2>&1 &
echo $! > "$pidfile"
