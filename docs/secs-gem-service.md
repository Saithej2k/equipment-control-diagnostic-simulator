# HSMS/SECS/GEM Gateway Service

The gateway can run an optional HSMS passive endpoint above the control loop:

```bash
./build/gateway-sim --secs-port 55007 --host-controlled
```

The service reads an immutable snapshot of loop state and posts host commands
into a bounded queue. The control loop drains that queue once per tick, so host
traffic cannot block CAN scheduling or device-node simulation.

## HSMS

The endpoint implements the E37 HSMS framing shape used by GEM hosts:

- 4-byte big-endian message length
- 10-byte HSMS header
- Select request/response
- Linktest request/response
- Separate request handling
- system bytes as transaction identifiers

## SECS-II

The gateway includes a compact E5 item encoder/decoder for the message bodies
used by this simulator:

- list
- ASCII
- binary
- unsigned 1-, 2-, and 4-byte integers
- signed 4-byte integers

## GEM Coverage

Implemented stream/functions:

| Message | Behavior |
| --- | --- |
| `S1F1/S1F2` | are-you-there response with model and revision |
| `S1F13/S1F14` | establish communication |
| `S1F17/S1F18` | request online, moving control state to remote |
| `S1F3/S1F4` | status variable reads |
| `S2F33/S2F34` | define reports acknowledgement |
| `S2F35/S2F36` | link event reports acknowledgement |
| `S2F37/S2F38` | enable event reports acknowledgement |
| `S2F41/S2F42` | remote commands: `START`, `STOP`, `RECIPE_SELECT` |
| `S5F1/S5F2` | equipment alarms from interlocks |
| `S6F11/S6F12` | event reports for recipe start, host stop, recipe select, recovery |

Status variables:

| SVID | Value |
| --- | --- |
| `101` | chamber pressure, scaled by 10 |
| `102` | flow setpoint, scaled by 100 |
| `103` | RF generator forward power in watts |
| `104` | loop phase code |

The RF generator connection is the end-to-end path:

```text
RF reflected-power trip -> CANopen TPDO/alarm -> gateway recovery -> S5F1 alarm
host S2F41 START -> bounded command queue -> recipe execution -> RF power S1F3/S1F4
```

## Validation

`make secs-test` starts the gateway on port `55007`, connects with
`scripts/validate_secs_host.py`, performs HSMS Select, reads S1F3 variables,
sends S2F41 `START`, verifies RF forward power appears through S1F4, and sends
S2F41 `STOP`.

The public `secsgem` Python package is also suitable for manual interop work.
The local validation script keeps the repository self-contained and exercises
the same HSMS and SECS-II frames over TCP.

