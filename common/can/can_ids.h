#ifndef ECD_CAN_IDS_H
#define ECD_CAN_IDS_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define ECD_CAN_COMMAND_BASE      0x100u
#define ECD_CAN_HEARTBEAT_BASE    0x180u
#define ECD_CAN_MEASUREMENT_BASE  0x240u
#define ECD_CAN_ALARM_BASE        0x300u
#define ECD_CAN_RECIPE_CONTROL    0x120u

#define ECD_CANOPEN_RPDO1_BASE    0x200u
#define ECD_CANOPEN_TPDO1_BASE    0x280u
#define ECD_CANOPEN_TPDO2_BASE    0x380u

#define ECD_CAN_DLC               8u

typedef enum {
    ECD_NODE_AXIS = 1,
    ECD_NODE_SERVO = 2,
    ECD_NODE_PUMP = 3,
    ECD_NODE_FLOW = 4,
    ECD_NODE_PRESSURE = 5,
    ECD_NODE_TEMPERATURE = 6,
    ECD_NODE_RF_GENERATOR = 7
} ecd_node_id_t;

typedef enum {
    ECD_COMMAND_NONE = 0,
    ECD_COMMAND_INITIALIZE = 1,
    ECD_COMMAND_CALIBRATE = 2,
    ECD_COMMAND_HOME = 3,
    ECD_COMMAND_EXECUTE = 4,
    ECD_COMMAND_SHUTDOWN = 5,
    ECD_COMMAND_RECOVER = 6,
    ECD_COMMAND_RF_ENABLE = 7,
    ECD_COMMAND_RF_DISABLE = 8
} ecd_command_code_t;

typedef enum {
    ECD_STATE_OFFLINE = 0,
    ECD_STATE_INITIALIZING = 1,
    ECD_STATE_READY = 2,
    ECD_STATE_CALIBRATING = 3,
    ECD_STATE_HOMING = 4,
    ECD_STATE_HOMED = 5,
    ECD_STATE_EXECUTING = 6,
    ECD_STATE_ALARM = 7,
    ECD_STATE_SHUTDOWN = 8,
    ECD_STATE_RECOVERING = 9,
    ECD_STATE_STANDBY = 10,
    ECD_STATE_RAMP = 11,
    ECD_STATE_MATCH_TUNE = 12,
    ECD_STATE_REGULATE = 13,
    ECD_STATE_FAULT = 14,
    ECD_STATE_SAFE = 15
} ecd_node_state_t;

typedef enum {
    ECD_ALARM_NONE = 0,
    ECD_ALARM_INVALID_TRANSITION = 1,
    ECD_ALARM_LIMIT_VIOLATION = 2,
    ECD_ALARM_STALE_MEASUREMENT = 3,
    ECD_ALARM_FRAME_ERROR = 4,
    ECD_ALARM_RECIPE_INTERRUPTED = 5,
    ECD_ALARM_REFLECTED_POWER_TRIP = 6,
    ECD_ALARM_STRIKE_TIMEOUT = 7,
    ECD_ALARM_OVER_TEMPERATURE = 8
} ecd_alarm_code_t;

typedef enum {
    ECD_RF_MODE_FORWARD = 0,
    ECD_RF_MODE_DELIVERED = 1
} ecd_rf_regulation_mode_t;

typedef enum {
    ECD_RF_FAULT_NONE = 0,
    ECD_RF_FAULT_REFLECTED_POWER = 1u << 0,
    ECD_RF_FAULT_STRIKE_TIMEOUT = 1u << 1,
    ECD_RF_FAULT_OVER_TEMPERATURE = 1u << 2,
    ECD_RF_FAULT_SETPOINT_RANGE = 1u << 3
} ecd_rf_fault_flags_t;

typedef struct {
    uint32_t id;
    uint8_t dlc;
    uint8_t data[ECD_CAN_DLC];
} ecd_can_frame_t;

static inline uint32_t ecd_command_can_id(uint8_t node_id)
{
    return ECD_CAN_COMMAND_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_heartbeat_can_id(uint8_t node_id)
{
    return ECD_CAN_HEARTBEAT_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_measurement_can_id(uint8_t node_id)
{
    return ECD_CAN_MEASUREMENT_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_alarm_can_id(uint8_t node_id)
{
    return ECD_CAN_ALARM_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_canopen_rpdo1_id(uint8_t node_id)
{
    return ECD_CANOPEN_RPDO1_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_canopen_tpdo1_id(uint8_t node_id)
{
    return ECD_CANOPEN_TPDO1_BASE + (uint32_t)node_id;
}

static inline uint32_t ecd_canopen_tpdo2_id(uint8_t node_id)
{
    return ECD_CANOPEN_TPDO2_BASE + (uint32_t)node_id;
}

#ifdef __cplusplus
}
#endif

#endif
