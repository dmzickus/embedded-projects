#!/usr/bin/env bash
# ha_meshflash.sh: Home Assistant side of the mesh OTA pipeline. Runs in the HA core container
# as shell_command.mesh_flash, started by script.mesh_flash_node (manual, or from the
# GitHub webhook automation).
#
#   ha_meshflash.sh <node>          start an update in the background
#   ha_meshflash.sh <node> --log    print the last run's log (shell_command returns it as stdout)
#
# Downloads <node>.bin ONLY from this repo's "mesh-<node>" release, then runs meshflash.sh in the
# background (shell_command is killed after 60 s; a mesh update takes a few minutes).
# Progress: /config/mesh/<node>.log. Result: the gateway publishes it to MQTT home/ota/status.
set -euo pipefail

REPO="dmzickus/embedded-projects"
DIR="/config/mesh"
ALLOWED="dylan_light_knob"          # nodes this pipeline may flash (space-separated)

NODE="${1:-}"
[[ "$NODE" =~ ^[a-z0-9_]+$ ]] && [[ " $ALLOWED " == *" $NODE "* ]] \
  || { echo "refusing node '$NODE' (allowed: $ALLOWED)" >&2; exit 1; }

mkdir -p "$DIR"
LOG="$DIR/$NODE.log"
BIN="$DIR/$NODE.bin"

if [ "${2:-}" = "--log" ]; then
  tail -n 60 "$LOG" 2>/dev/null || echo "no log yet for $NODE"
  exit 0
fi

if [ "${2:-}" != "--fg" ]; then
  # detach so shell_command returns at once; the child keeps running after HA's 60 s timeout
  setsid nohup bash "$0" "$NODE" --fg > "$LOG" 2>&1 < /dev/null &
  echo "started; log: $LOG"
  exit 0
fi

exec 9>"$DIR/.lock"
flock -n 9 || { echo "another mesh update is running" >&2; exit 1; }   # gateway streams one at a time
echo "[$(date '+%F %T')] mesh OTA for $NODE"
curl -fsSL --max-time 120 -o "$BIN.tmp" \
  "https://github.com/$REPO/releases/download/mesh-$NODE/$NODE.bin"
mv "$BIN.tmp" "$BIN"
echo "downloaded $(stat -c %s "$BIN") bytes"

GW_CACHE="$DIR/gw_host" SECRETS=/config/secrets.yaml bash "$DIR/meshflash.sh" "$NODE" "$BIN"
