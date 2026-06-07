# Equipment Control and Diagnostic Simulator

An end-to-end simulator for a test bench made of STM32-style FreeRTOS device
nodes, a Linux control gateway with HSMS/SECS/GEM, deterministic CAN fault
replay, and a WPF diagnostic workbench.

## System Model

The simulator coordinates seven device nodes over a virtual CAN bus:

- robot axis
- servo motor
- pump
- flow controller
- pressure sensor
- temperature sensor
- RF generator

The Linux gateway drives each node through initialization, calibration, homing,
recipe execution, alarm handling, shutdown, and recovery states. The RF
generator follows `OFF -> STANDBY -> RAMP -> MATCH_TUNE -> REGULATE` with
interlock-driven `FAULT` and `SAFE` handling. The gateway records a JSONL event
stream that can be replayed or opened in the desktop workbench for test-bench
troubleshooting.

## Repository Layout

| Path | Purpose |
| --- | --- |
| `common/can` | Shared CAN identifiers and DBC contract |
| `firmware/freertos_nodes` | STM32/FreeRTOS-oriented C node tasks and handlers |
| `gateway` | C++20 Linux control gateway and virtual CAN simulator |
| `configs` | Bench timing, limits, and fault profiles |
| `recipes` | Deterministic recipe definitions |
| `ui/DiagnosticWorkbench` | C#/.NET WPF log viewer and troubleshooting UI |
| `scripts` | Validation helpers |
| `docs` | State-machine, CANopen, and GEM notes |

## Build And Run

The host simulator builds with a C++20 compiler and `make`.

```bash
make
make test
make secs-test
```

Run a nominal recipe:

```bash
./build/gateway-sim \
  --config configs/bench.cfg \
  --recipe recipes/axis_flow_recipe.csv \
  --log build/nominal-events.jsonl
```

Run a deterministic fault replay:

```bash
make replay
make rf-replay
```

Run the HSMS/SECS/GEM endpoint manually:

```bash
./build/gateway-sim \
  --config configs/bench.cfg \
  --recipe recipes/axis_flow_recipe.csv \
  --log build/secs-gem-events.jsonl \
  --secs-port 55007 \
  --host-controlled
```

On Windows, build the diagnostic workbench:

```powershell
dotnet build ui/DiagnosticWorkbench/DiagnosticWorkbench.csproj
```

Open the generated `build/*.jsonl` event log from the workbench to inspect node
state transitions, injected faults, alarms, recovery actions, and raw CAN frame
metadata.

## Fault Replay

Fault profiles are CSV files with the format:

```text
tick,action,frame_id,node_id,value,notes
```

Supported actions include:

- `drop`: drop a matching CAN frame
- `delay`: delay a matching CAN frame by `value` ticks
- `corrupt`: perturb a matching frame payload
- `stale`: hold a node measurement for `value` ticks
- `limit`: override a node setpoint to provoke a limit violation
- `mismatch`: force the RF generator match network into high reflected power
- `over_temp`: force the RF generator over-temperature interlock
- `invalid_transition`: send an out-of-sequence command
- `interrupt_recipe`: abort execution and drive recovery

All replay decisions are deterministic and logged with tick, source, node,
state, event type, frame id, and message text.
