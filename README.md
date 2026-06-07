# Equipment Control and Diagnostic Simulator

An end-to-end simulator for a test bench made of STM32-style FreeRTOS device
nodes, a Linux control gateway, deterministic CAN fault replay, and a WPF
diagnostic workbench.

## System Model

The simulator coordinates six device nodes over a virtual CAN bus:

- robot axis
- servo motor
- pump
- flow controller
- pressure sensor
- temperature sensor

The Linux gateway drives each node through initialization, calibration, homing,
recipe execution, alarm handling, shutdown, and recovery states. It records a
JSONL event stream that can be replayed or opened in the desktop workbench for
test-bench troubleshooting.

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

## Build And Run

The host simulator builds with a C++20 compiler and `make`.

```bash
make
make test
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
- `invalid_transition`: send an out-of-sequence command
- `interrupt_recipe`: abort execution and drive recovery

All replay decisions are deterministic and logged with tick, source, node,
state, event type, frame id, and message text.

