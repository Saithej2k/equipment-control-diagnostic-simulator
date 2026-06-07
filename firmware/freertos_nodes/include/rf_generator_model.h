#ifndef ECD_RF_GENERATOR_MODEL_H
#define ECD_RF_GENERATOR_MODEL_H

#include <stdint.h>

#include "can/can_ids.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    ecd_node_state_t state;
    ecd_alarm_code_t alarm;
    uint16_t forward_power_w;
    uint16_t reflected_power_w;
    uint16_t delivered_power_w;
    int16_t match_position;
    uint16_t setpoint_w;
    uint16_t ramp_rate_w_per_tick;
    ecd_rf_regulation_mode_t mode;
    uint8_t fault_flags;
    uint8_t reflected_trip_ticks;
    uint8_t strike_ticks;
    uint16_t mismatch_permille;
    uint8_t enabled;
    uint16_t sequence;
} ecd_rf_generator_t;

void ecd_rf_generator_init(ecd_rf_generator_t *generator);
void ecd_rf_generator_apply_rpdo(
    ecd_rf_generator_t *generator,
    uint8_t enable,
    uint16_t setpoint_w,
    uint16_t ramp_rate_w_per_tick,
    ecd_rf_regulation_mode_t mode);
void ecd_rf_generator_inject_mismatch(ecd_rf_generator_t *generator, uint16_t mismatch_permille);
void ecd_rf_generator_cycle(ecd_rf_generator_t *generator);

ecd_can_frame_t ecd_rf_generator_make_power_tpdo(const ecd_rf_generator_t *generator);
ecd_can_frame_t ecd_rf_generator_make_status_tpdo(const ecd_rf_generator_t *generator);

#ifdef __cplusplus
}
#endif

#endif
