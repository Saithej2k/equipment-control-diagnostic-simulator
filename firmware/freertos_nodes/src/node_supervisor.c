#include "node_contract.h"

#include <math.h>
#include <string.h>

static uint8_t checksum(const ecd_can_frame_t *frame)
{
    uint8_t sum = (uint8_t)(frame->id & 0xffu);
    for (uint8_t i = 0; i < ECD_CAN_DLC - 1u; ++i) {
        sum = (uint8_t)(sum + frame->data[i]);
    }
    return sum;
}

static void put_i16(uint8_t *data, int16_t value)
{
    data[0] = (uint8_t)(value & 0xff);
    data[1] = (uint8_t)((value >> 8) & 0xff);
}

static ecd_can_frame_t make_frame(uint32_t id)
{
    ecd_can_frame_t frame;
    frame.id = id;
    frame.dlc = ECD_CAN_DLC;
    memset(frame.data, 0, sizeof(frame.data));
    return frame;
}

static bool can_initialize(ecd_node_state_t state)
{
    return state == ECD_STATE_OFFLINE || state == ECD_STATE_SHUTDOWN;
}

static bool can_calibrate(ecd_node_state_t state)
{
    return state == ECD_STATE_READY;
}

static bool can_home(ecd_node_state_t state)
{
    return state == ECD_STATE_READY;
}

static bool can_execute(ecd_node_state_t state)
{
    return state == ECD_STATE_HOMED || state == ECD_STATE_READY || state == ECD_STATE_EXECUTING;
}

void ecd_node_init_context(
    ecd_node_context_t *node,
    uint8_t id,
    ecd_node_kind_t kind,
    float limit)
{
    if (node == 0) {
        return;
    }

    node->id = id;
    node->kind = kind;
    node->state = ECD_STATE_OFFLINE;
    node->alarm = ECD_ALARM_NONE;
    node->measurement = 0.0f;
    node->setpoint = 0.0f;
    node->limit = limit;
    node->sequence = 0;
    node->stale_ticks = 0;
}

bool ecd_node_apply_command(
    ecd_node_context_t *node,
    ecd_command_code_t command,
    float setpoint)
{
    if (node == 0) {
        return false;
    }

    node->sequence++;

    if (node->state == ECD_STATE_ALARM && command != ECD_COMMAND_RECOVER) {
        node->alarm = ECD_ALARM_INVALID_TRANSITION;
        return false;
    }

    if (fabsf(setpoint) > node->limit && command == ECD_COMMAND_EXECUTE) {
        node->state = ECD_STATE_ALARM;
        node->alarm = ECD_ALARM_LIMIT_VIOLATION;
        return false;
    }

    switch (command) {
    case ECD_COMMAND_INITIALIZE:
        if (!can_initialize(node->state)) {
            node->state = ECD_STATE_ALARM;
            node->alarm = ECD_ALARM_INVALID_TRANSITION;
            return false;
        }
        node->state = ECD_STATE_READY;
        node->alarm = ECD_ALARM_NONE;
        return true;
    case ECD_COMMAND_CALIBRATE:
        if (!can_calibrate(node->state)) {
            node->state = ECD_STATE_ALARM;
            node->alarm = ECD_ALARM_INVALID_TRANSITION;
            return false;
        }
        node->state = ECD_STATE_READY;
        node->alarm = ECD_ALARM_NONE;
        return true;
    case ECD_COMMAND_HOME:
        if (!can_home(node->state)) {
            node->state = ECD_STATE_ALARM;
            node->alarm = ECD_ALARM_INVALID_TRANSITION;
            return false;
        }
        node->setpoint = 0.0f;
        node->state = ECD_STATE_HOMED;
        node->alarm = ECD_ALARM_NONE;
        return true;
    case ECD_COMMAND_EXECUTE:
        if (!can_execute(node->state)) {
            node->state = ECD_STATE_ALARM;
            node->alarm = ECD_ALARM_INVALID_TRANSITION;
            return false;
        }
        node->setpoint = setpoint;
        node->state = ECD_STATE_EXECUTING;
        node->alarm = ECD_ALARM_NONE;
        return true;
    case ECD_COMMAND_SHUTDOWN:
        node->setpoint = 0.0f;
        node->state = ECD_STATE_SHUTDOWN;
        node->alarm = ECD_ALARM_NONE;
        return true;
    case ECD_COMMAND_RECOVER:
        node->setpoint = 0.0f;
        node->state = ECD_STATE_READY;
        node->alarm = ECD_ALARM_NONE;
        node->stale_ticks = 0;
        return true;
    case ECD_COMMAND_NONE:
    default:
        return true;
    }
}

void ecd_node_sample(ecd_node_context_t *node, float response_rate)
{
    if (node == 0) {
        return;
    }

    if (node->stale_ticks > 0u) {
        node->stale_ticks--;
        return;
    }

    if (node->state == ECD_STATE_EXECUTING || node->state == ECD_STATE_HOMED || node->state == ECD_STATE_READY) {
        const float delta = node->setpoint - node->measurement;
        node->measurement += delta * response_rate;
    }
}

void ecd_node_hold_measurement(ecd_node_context_t *node, uint8_t ticks)
{
    if (node != 0) {
        node->stale_ticks = ticks;
    }
}

ecd_can_frame_t ecd_node_make_heartbeat(const ecd_node_context_t *node)
{
    ecd_can_frame_t frame = make_frame(ecd_heartbeat_can_id(node->id));
    frame.data[0] = node->id;
    frame.data[1] = (uint8_t)node->state;
    frame.data[2] = (uint8_t)node->alarm;
    frame.data[3] = (uint8_t)(node->sequence & 0xffu);
    frame.data[4] = (uint8_t)((node->sequence >> 8) & 0xffu);
    frame.data[7] = checksum(&frame);
    return frame;
}

ecd_can_frame_t ecd_node_make_measurement(const ecd_node_context_t *node)
{
    ecd_can_frame_t frame = make_frame(ecd_measurement_can_id(node->id));
    const int16_t scaled = (int16_t)lroundf(node->measurement * 10.0f);
    frame.data[0] = node->id;
    frame.data[1] = (uint8_t)node->state;
    put_i16(&frame.data[2], scaled);
    frame.data[4] = (uint8_t)(node->sequence & 0xffu);
    frame.data[5] = (uint8_t)((node->sequence >> 8) & 0xffu);
    frame.data[7] = checksum(&frame);
    return frame;
}

ecd_can_frame_t ecd_node_make_alarm(const ecd_node_context_t *node)
{
    ecd_can_frame_t frame = make_frame(ecd_alarm_can_id(node->id));
    frame.data[0] = node->id;
    frame.data[1] = (uint8_t)node->alarm;
    frame.data[2] = (uint8_t)node->state;
    frame.data[3] = (uint8_t)(node->sequence & 0xffu);
    frame.data[4] = (uint8_t)((node->sequence >> 8) & 0xffu);
    frame.data[7] = checksum(&frame);
    return frame;
}

const char *ecd_state_name(ecd_node_state_t state)
{
    switch (state) {
    case ECD_STATE_OFFLINE:
        return "Offline";
    case ECD_STATE_INITIALIZING:
        return "Initializing";
    case ECD_STATE_READY:
        return "Ready";
    case ECD_STATE_CALIBRATING:
        return "Calibrating";
    case ECD_STATE_HOMING:
        return "Homing";
    case ECD_STATE_HOMED:
        return "Homed";
    case ECD_STATE_EXECUTING:
        return "Executing";
    case ECD_STATE_ALARM:
        return "Alarm";
    case ECD_STATE_SHUTDOWN:
        return "Shutdown";
    case ECD_STATE_RECOVERING:
        return "Recovering";
    case ECD_STATE_STANDBY:
        return "Standby";
    case ECD_STATE_RAMP:
        return "Ramp";
    case ECD_STATE_MATCH_TUNE:
        return "MatchTune";
    case ECD_STATE_REGULATE:
        return "Regulate";
    case ECD_STATE_FAULT:
        return "Fault";
    case ECD_STATE_SAFE:
        return "Safe";
    default:
        return "Unknown";
    }
}

const char *ecd_alarm_name(ecd_alarm_code_t alarm)
{
    switch (alarm) {
    case ECD_ALARM_NONE:
        return "None";
    case ECD_ALARM_INVALID_TRANSITION:
        return "InvalidTransition";
    case ECD_ALARM_LIMIT_VIOLATION:
        return "LimitViolation";
    case ECD_ALARM_STALE_MEASUREMENT:
        return "StaleMeasurement";
    case ECD_ALARM_FRAME_ERROR:
        return "FrameError";
    case ECD_ALARM_RECIPE_INTERRUPTED:
        return "RecipeInterrupted";
    case ECD_ALARM_REFLECTED_POWER_TRIP:
        return "ReflectedPowerTrip";
    case ECD_ALARM_STRIKE_TIMEOUT:
        return "StrikeTimeout";
    case ECD_ALARM_OVER_TEMPERATURE:
        return "OverTemperature";
    default:
        return "Unknown";
    }
}
