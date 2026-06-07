# RF Generator CANopen Object Dictionary Sketch

The RF generator is node `7` on the simulator CAN network. Its PDOs use
manufacturer-specific application objects while keeping each PDO at or below the
8-byte CAN data limit.

| Index | Sub | Type | Direction | Description |
| --- | --- | --- | --- | --- |
| `0x2000` | `0x01` | `U8` | RPDO | enable command |
| `0x2000` | `0x02` | `U16` | RPDO | power setpoint in watts |
| `0x2000` | `0x03` | `U16` | RPDO | ramp rate in watts per control tick |
| `0x2000` | `0x04` | `U8` | RPDO | regulation mode: `0` forward, `1` delivered |
| `0x2100` | `0x01` | `U16` | TPDO1 | forward power in watts |
| `0x2100` | `0x02` | `U16` | TPDO1 | reflected power in watts |
| `0x2100` | `0x03` | `U16` | TPDO1 | delivered power in watts |
| `0x2101` | `0x01` | `I16` | TPDO2 | match-network position |
| `0x2101` | `0x02` | `U8` | TPDO2 | RF generator state |
| `0x2101` | `0x03` | `U8` | TPDO2 | RF interlock fault flags |

PDO COB-IDs:

| PDO | COB-ID |
| --- | --- |
| RPDO1 | `0x207` |
| TPDO1 power telemetry | `0x287` |
| TPDO2 match/status/faults | `0x387` |

State path:

```text
OFF -> STANDBY -> RAMP -> MATCH_TUNE -> REGULATE -> SAFE
                          \-> FAULT -> SAFE
```

Interlock fault flags:

| Bit | Meaning |
| --- | --- |
| `0x01` | reflected-power trip |
| `0x02` | strike timeout |
| `0x04` | over-temperature |
| `0x08` | setpoint over range |

