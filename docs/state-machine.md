# Bench State Machine

The gateway keeps the bench in one of the following high-level phases:

| Phase | Description |
| --- | --- |
| `Boot` | All nodes are offline and awaiting initialization |
| `Initialize` | Gateway sends initialization commands and waits for ready heartbeats |
| `Calibrate` | Sensors and actuators apply calibration routines |
| `Home` | Axis and servo move to their safe reference positions |
| `Execute` | Recipe setpoints are streamed to each node |
| `Alarm` | A fault or invalid transition blocks normal command flow |
| `Recover` | Gateway clears alarms, reinitializes affected nodes, and verifies telemetry |
| `Shutdown` | Nodes receive a controlled stop and publish final heartbeat frames |

Each device node has its own state machine and rejects commands that are not
valid for its current state. Rejections are published as CAN alarm frames and
captured in the JSONL event log.

The RF generator adds a power-delivery sub-state machine:

| RF State | Description |
| --- | --- |
| `Safe` | output disabled, no RF drive |
| `Standby` | initialized and ready for an RPDO enable command |
| `Ramp` | forward power is rising at the commanded ramp rate |
| `MatchTune` | match-network position is moving while reflected power decays |
| `Regulate` | PI loop trims forward power to hold delivered power |
| `Fault` | interlock latched before foldback to `Safe` |

Reflected-power trip, strike timeout, over-temperature, and setpoint over-range
all surface through the same alarm/recovery path as the other nodes.
