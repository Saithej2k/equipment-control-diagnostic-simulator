#ifndef ECD_NODE_CONTRACT_H
#define ECD_NODE_CONTRACT_H

#include <stdbool.h>
#include <stdint.h>

#include "can/can_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    ECD_KIND_AXIS,
    ECD_KIND_SERVO,
    ECD_KIND_PUMP,
    ECD_KIND_FLOW_CONTROLLER,
    ECD_KIND_PRESSURE_SENSOR,
    ECD_KIND_TEMPERATURE_SENSOR,
    ECD_KIND_RF_GENERATOR
} ecd_node_kind_t;

typedef struct {
    uint8_t id;
    ecd_node_kind_t kind;
    ecd_node_state_t state;
    ecd_alarm_code_t alarm;
    float measurement;
    float setpoint;
    float limit;
    uint16_t sequence;
    uint8_t stale_ticks;
} ecd_node_context_t;

void ecd_node_init_context(
    ecd_node_context_t *node,
    uint8_t id,
    ecd_node_kind_t kind,
    float limit);

bool ecd_node_apply_command(
    ecd_node_context_t *node,
    ecd_command_code_t command,
    float setpoint);

void ecd_node_sample(ecd_node_context_t *node, float response_rate);
void ecd_node_hold_measurement(ecd_node_context_t *node, uint8_t ticks);

ecd_can_frame_t ecd_node_make_heartbeat(const ecd_node_context_t *node);
ecd_can_frame_t ecd_node_make_measurement(const ecd_node_context_t *node);
ecd_can_frame_t ecd_node_make_alarm(const ecd_node_context_t *node);

const char *ecd_state_name(ecd_node_state_t state);
const char *ecd_alarm_name(ecd_alarm_code_t alarm);

#ifdef __cplusplus
}
#endif

#endif
