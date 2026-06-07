#!/usr/bin/env sh
set -eu

mkdir -p build

./build/gateway-sim \
  --config configs/bench.cfg \
  --recipe recipes/axis_flow_recipe.csv \
  --log build/nominal-events.jsonl

./build/gateway-sim \
  --config configs/bench.cfg \
  --recipe recipes/axis_flow_recipe.csv \
  --fault configs/fault_profiles/replay_faults.csv \
  --log build/fault-replay-events.jsonl

grep -q "SYSTEM_READY" build/nominal-events.jsonl
grep -q "RECIPE_COMPLETE" build/nominal-events.jsonl
grep -q "FAULT_INJECTED" build/fault-replay-events.jsonl
grep -q "RECOVERY_COMPLETE" build/fault-replay-events.jsonl

printf '%s\n' "smoke tests passed"

