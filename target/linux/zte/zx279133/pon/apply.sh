#!/bin/sh
set -eu
pidfile=/ram/zte-pond.pid
if [ -s "$pidfile" ]; then
  read -r pid < "$pidfile" || pid=
  case "$pid" in ''|*[!0-9]*) ;; *) kill -HUP "$pid" 2>/dev/null && exit 0 || : ;; esac
fi
exec "$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)/start.sh"
