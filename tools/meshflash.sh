#!/usr/bin/env bash
# meshflash.sh: push a compiled .bin to one ESP-NOW mesh node through the gateway's OTA web UI.
#
#   GW_HOST=192.168.1.x GW_USER=admin GW_PASS=... tools/meshflash.sh <device_id> <firmware.bin>
#
# Logs in, finds the node's MAC in the gateway's device list, stages the firmware,
# then waits for the node to check in, take the stream, and report ota_ok.
# Note: the gateway keeps one login session, so this signs out any open browser tab.
set -euo pipefail

DEVICE="${1:?usage: meshflash.sh <device_id> <firmware.bin>}"
BIN="${2:?usage: meshflash.sh <device_id> <firmware.bin>}"
: "${GW_HOST:?set GW_HOST}" "${GW_USER:?set GW_USER}" "${GW_PASS:?set GW_PASS}"
TIMEOUT_S="${TIMEOUT_S:-300}"   # nodes check in at least every 60 s; streaming takes a few minutes

BASE="http://$GW_HOST"
JAR="$(mktemp)"; trap 'rm -f "$JAR"' EXIT
c() { curl -sS --max-time 30 -b "$JAR" -c "$JAR" "$@"; }

[ -s "$BIN" ] || { echo "firmware not found: $BIN" >&2; exit 1; }

# 1. Log in (form post -> session cookie)
c -o /dev/null --data-urlencode "username=$GW_USER" --data-urlencode "password=$GW_PASS" "$BASE/login"
grep -q ota_session "$JAR" || { echo "login failed" >&2; exit 1; }

# 2. Find the node's MAC: <option value='AA:BB:..'>device_id (topic) - Ns ago</option>
MAC="$(c "$BASE/" | grep -oE "<option value='[0-9A-F:]{17}'>${DEVICE} \(" | grep -oE '[0-9A-F:]{17}' | head -1 || true)"
[ -n "$MAC" ] || { echo "$DEVICE not in the gateway's device list (has it sent a packet since the gateway booted?)" >&2; exit 1; }
echo "Target: $DEVICE ($MAC), $(stat -c %s "$BIN") bytes"

# 3. Stage the firmware
CODE="$(c -o /tmp/meshflash_resp -w '%{http_code}' -F "target_mac=$MAC" -F "update=@$BIN;type=application/octet-stream" \
        "$BASE/update?target_mac=$MAC")"
echo "Gateway: $(cat /tmp/meshflash_resp)"
[ "$CODE" = 200 ] || exit 1

# 4. Follow /status until the node verifies or the gateway gives up
last_state=""; deadline=$(( $(date +%s) + TIMEOUT_S ))
while [ "$(date +%s)" -lt "$deadline" ]; do
  sleep 3
  status="$(c "$BASE/status")" || continue
  state="$(printf '%s' "$status" | python3 -c 'import json,sys; print(json.load(sys.stdin)["state"])')"
  if [ "$state" != "$last_state" ]; then echo "[$(date +%T)] $state"; last_state="$state"; fi
  if [ "$state" = idle ]; then
    logs="$(printf '%s' "$status" | python3 -c 'import json,sys; print("\n".join(json.load(sys.stdin)["logs"][-5:]))')"
    echo "$logs"
    outcome="$(grep -E 'OTA (VERIFIED|FAILED|WARNING|failed)|canceled' <<<"$logs" | tail -1 || true)"
    grep -q "OTA VERIFIED: $DEVICE" <<<"$outcome" && { echo "OK: $DEVICE updated"; exit 0; }
    echo "FAILED: $DEVICE did not confirm the update" >&2; exit 1
  fi
done

echo "Timed out after ${TIMEOUT_S}s; cancelling the staged update" >&2
c -o /dev/null -X POST "$BASE/cancel" || true
exit 1
