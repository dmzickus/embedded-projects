#!/usr/bin/env bash
# meshflash.sh: push a compiled .bin to one ESP-NOW mesh node through the gateway's OTA web UI.
#
#   tools/meshflash.sh <device_id> <firmware.bin>
#
# Env (all optional): GW_HOST (else found by sweeping MESH_SUBNET.0/24 and cached),
# GW_USER / GW_PASS (else mesh_gw_user / mesh_gw_pass from HA's secrets.yaml).
#
# Logs in, finds the node's MAC in the gateway's device list, stages the firmware,
# then waits for the node to check in, take the stream, and report ota_ok.
# Note: the gateway keeps one login session, so this signs out any open browser tab.
set -euo pipefail

DEVICE="${1:?usage: meshflash.sh <device_id> <firmware.bin>}"
BIN="${2:?usage: meshflash.sh <device_id> <firmware.bin>}"
TIMEOUT_S="${TIMEOUT_S:-300}"   # nodes check in at least every 60 s; streaming takes a few minutes
MESH_SUBNET="${MESH_SUBNET:-192.168.1}"            # /24 to sweep when GW_HOST isn't set
GW_CACHE="${GW_CACHE:-${TMPDIR:-/tmp}/mesh_gw_host}"
SECRETS="${SECRETS:-/config/secrets.yaml}"          # HA secrets file, used when GW_USER/GW_PASS aren't set

JAR="$(mktemp)"; trap 'rm -f "$JAR"' EXIT
c() { curl -sS --max-time 30 -b "$JAR" -c "$JAR" "$@"; }

[ -s "$BIN" ] || { echo "firmware not found: $BIN" >&2; exit 1; }

# Credentials: env, else mesh_gw_user / mesh_gw_pass from HA's secrets.yaml
secret() { sed -nE "s/^$1:[[:space:]]*['\"]?([^'\"]*)['\"]?[[:space:]]*$/\1/p" "$SECRETS" 2>/dev/null | head -1; }
GW_USER="${GW_USER:-$(secret mesh_gw_user)}"
GW_PASS="${GW_PASS:-$(secret mesh_gw_pass)}"
[ -n "$GW_USER" ] && [ -n "$GW_PASS" ] || { echo "no gateway login (set GW_USER/GW_PASS or mesh_gw_* in $SECRETS)" >&2; exit 1; }

# Gateway address: env, else the cached one if it still answers, else sweep the subnet
# for its login page. DHCP can move it, so nothing depends on a reservation.
is_gw() { curl -s --max-time 2 "http://$1/login" 2>/dev/null | grep -q "ESP-NOW OTA Portal"; }
if [ -z "${GW_HOST:-}" ]; then
  cached="$(cat "$GW_CACHE" 2>/dev/null || true)"
  if [ -n "$cached" ] && is_gw "$cached"; then
    GW_HOST="$cached"
  else
    echo "Looking for the gateway on $MESH_SUBNET.0/24..."
    export -f is_gw
    GW_HOST="$(seq 1 254 | xargs -P 64 -I{} bash -c "is_gw $MESH_SUBNET.{} && echo $MESH_SUBNET.{}" | head -1 || true)"
    [ -n "$GW_HOST" ] || { echo "gateway not found on $MESH_SUBNET.0/24" >&2; exit 1; }
    echo "$GW_HOST" > "$GW_CACHE"
  fi
fi
echo "Gateway: $GW_HOST"
BASE="http://$GW_HOST"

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
echo "Staged: $(cat /tmp/meshflash_resp)"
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
    if grep -q "OTA WARNING: No confirmation from $DEVICE" <<<"$outcome"; then
      # The gateway (Dec 2026 firmware) checks its 15 s verify window against a millis() value taken
      # before the stream started, so after any multi-minute stream it gives up instantly. The node's
      # own ota_ok / ota_fail on its status topic is the real answer (HA's result automation uses it).
      echo "UNCONFIRMED: stream finished; the gateway didn't wait for $DEVICE's reply. Check its status topic." >&2
      exit 2
    fi
    echo "FAILED: $DEVICE did not confirm the update" >&2; exit 1
  fi
done

echo "Timed out after ${TIMEOUT_S}s; cancelling the staged update" >&2
c -o /dev/null -X POST "$BASE/cancel" || true
exit 1
