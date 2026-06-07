#!/usr/bin/env sh
set -eu

PORT="${1:-55007}"
LOG="build/secs-gem-events.jsonl"

mkdir -p build

./build/gateway-sim \
  --config configs/bench.cfg \
  --recipe recipes/axis_flow_recipe.csv \
  --log "$LOG" \
  --secs-port "$PORT" \
  --host-controlled &

GATEWAY_PID="$!"
trap 'kill "$GATEWAY_PID" 2>/dev/null || true; wait "$GATEWAY_PID" 2>/dev/null || true' EXIT INT TERM

python3 scripts/validate_secs_host.py --port "$PORT"

wait "$GATEWAY_PID" || true
grep -q "REMOTE_COMMAND_RX" "$LOG"
grep -q "RECIPE_START" "$LOG"
