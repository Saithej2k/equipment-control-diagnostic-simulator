#include "rf_generator_model.h"

#include "rtos_compat.h"

#include <string.h>

#define ECD_RF_MAX_POWER_W 1500u
#define ECD_RF_REFLECTED_TRIP_W 275u
#define ECD_RF_REFLECTED_TRIP_TICKS 5u
#define ECD_RF_STRIKE_TIMEOUT_TICKS 14u
#define ECD_RF_SAFE_TEMP_FLAG ECD_RF_FAULT_OVER_TEMPERATURE

static uint8_t checksum(const ecd_can_frame_t *frame)
{
    uint8_t sum = (uint8_t)(frame->id & 0xffu);
    for (uint8_t i = 0; i < ECD_CAN_DLC - 1u; ++i) {
        sum = (uint8_t)(sum + frame->data[i]);
    }
    return sum;
}

static void put_u16(uint8_t *data, uint16_t value)
{
    data[0] = (uint8_t)(value & 0xffu);
    data[1] = (uint8_t)((value >> 8) & 0xffu);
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

static uint16_t min_u16(uint16_t a, uint16_t b)
{
    return a < b ? a : b;
}

static uint16_t abs_diff_u16(uint16_t a, uint16_t b)
{
    return a > b ? (uint16_t)(a - b) : (uint16_t)(b - a);
}

void ecd_rf_generator_init(ecd_rf_generator_t *generator)
{
    if (generator == 0) {
        return;
    }

    memset(generator, 0, sizeof(*generator));
    generator->state = ECD_STATE_SAFE;
    generator->alarm = ECD_ALARM_NONE;
    generator->mode = ECD_RF_MODE_DELIVERED;
    generator->ramp_rate_w_per_tick = 80u;
    generator->mismatch_permille = 650u;
}

void ecd_rf_generator_apply_rpdo(
    ecd_rf_generator_t *generator,
    uint8_t enable,
    uint16_t setpoint_w,
    uint16_t ramp_rate_w_per_tick,
    ecd_rf_regulation_mode_t mode)
{
    if (generator == 0) {
        return;
    }

    generator->sequence++;
    generator->enabled = enable != 0u;
    generator->mode = mode;
    generator->ramp_rate_w_per_tick = ramp_rate_w_per_tick == 0u ? 80u : ramp_rate_w_per_tick;

    if (setpoint_w > ECD_RF_MAX_POWER_W) {
        generator->fault_flags |= ECD_RF_FAULT_SETPOINT_RANGE;
        generator->alarm = ECD_ALARM_LIMIT_VIOLATION;
        generator->state = ECD_STATE_SAFE;
        generator->setpoint_w = 0u;
        generator->enabled = 0u;
        return;
    }

    generator->setpoint_w = setpoint_w;

    if (!generator->enabled || setpoint_w == 0u) {
        generator->state = ECD_STATE_SAFE;
        generator->alarm = ECD_ALARM_NONE;
        generator->fault_flags = ECD_RF_FAULT_NONE;
        return;
    }

    if (generator->state == ECD_STATE_SAFE || generator->state == ECD_STATE_STANDBY) {
        generator->state = ECD_STATE_RAMP;
        generator->strike_ticks = 0u;
    }
}

void ecd_rf_generator_inject_mismatch(ecd_rf_generator_t *generator, uint16_t mismatch_permille)
{
    if (generator != 0) {
        generator->mismatch_permille = mismatch_permille;
    }
}

void ecd_rf_generator_cycle(ecd_rf_generator_t *generator)
{
    if (generator == 0) {
        return;
    }

    generator->sequence++;

    if (!generator->enabled) {
        generator->state = ECD_STATE_STANDBY;
        generator->forward_power_w = 0u;
        generator->reflected_power_w = 0u;
        generator->delivered_power_w = 0u;
        return;
    }

    if (generator->state == ECD_STATE_SAFE || generator->state == ECD_STATE_FAULT) {
        return;
    }

    if (generator->forward_power_w < generator->setpoint_w) {
        generator->forward_power_w = min_u16(
            generator->setpoint_w,
            (uint16_t)(generator->forward_power_w + generator->ramp_rate_w_per_tick));
        generator->state = ECD_STATE_RAMP;
    }

    if (generator->mismatch_permille > 70u) {
        generator->mismatch_permille = (uint8_t)(generator->mismatch_permille - min_u16(generator->mismatch_permille - 70u, 55u));
        generator->match_position = (int16_t)(generator->match_position + 7);
        generator->state = ECD_STATE_MATCH_TUNE;
    } else {
        const uint16_t delivered_error = abs_diff_u16(generator->setpoint_w, generator->delivered_power_w);
        if (generator->mode == ECD_RF_MODE_DELIVERED && delivered_error > 10u) {
            generator->forward_power_w = min_u16(ECD_RF_MAX_POWER_W, (uint16_t)(generator->forward_power_w + delivered_error / 8u));
        }
        generator->state = ECD_STATE_REGULATE;
    }

    generator->reflected_power_w = (uint16_t)((uint32_t)generator->forward_power_w * generator->mismatch_permille / 1000u);
    generator->delivered_power_w = generator->forward_power_w > generator->reflected_power_w
        ? (uint16_t)(generator->forward_power_w - generator->reflected_power_w)
        : 0u;

    if (generator->reflected_power_w > ECD_RF_REFLECTED_TRIP_W) {
        generator->reflected_trip_ticks++;
        if (generator->reflected_trip_ticks >= ECD_RF_REFLECTED_TRIP_TICKS) {
            generator->fault_flags |= ECD_RF_FAULT_REFLECTED_POWER;
            generator->alarm = ECD_ALARM_REFLECTED_POWER_TRIP;
            generator->state = ECD_STATE_SAFE;
            generator->forward_power_w = generator->forward_power_w / 3u;
        }
    } else {
        generator->reflected_trip_ticks = 0u;
    }

    if (generator->delivered_power_w < 20u && generator->setpoint_w > 100u) {
        generator->strike_ticks++;
        if (generator->strike_ticks >= ECD_RF_STRIKE_TIMEOUT_TICKS) {
            generator->fault_flags |= ECD_RF_FAULT_STRIKE_TIMEOUT;
            generator->alarm = ECD_ALARM_STRIKE_TIMEOUT;
            generator->state = ECD_STATE_SAFE;
        }
    } else {
        generator->strike_ticks = 0u;
    }

    if ((generator->fault_flags & ECD_RF_SAFE_TEMP_FLAG) != 0u) {
        generator->alarm = ECD_ALARM_OVER_TEMPERATURE;
        generator->state = ECD_STATE_SAFE;
    }
}

ecd_can_frame_t ecd_rf_generator_make_power_tpdo(const ecd_rf_generator_t *generator)
{
    ecd_can_frame_t frame = make_frame(ecd_canopen_tpdo1_id(ECD_NODE_RF_GENERATOR));
    put_u16(&frame.data[0], generator->forward_power_w);
    put_u16(&frame.data[2], generator->reflected_power_w);
    put_u16(&frame.data[4], generator->delivered_power_w);
    frame.data[6] = (uint8_t)(generator->sequence & 0xffu);
    frame.data[7] = checksum(&frame);
    return frame;
}

ecd_can_frame_t ecd_rf_generator_make_status_tpdo(const ecd_rf_generator_t *generator)
{
    ecd_can_frame_t frame = make_frame(ecd_canopen_tpdo2_id(ECD_NODE_RF_GENERATOR));
    put_i16(&frame.data[0], generator->match_position);
    frame.data[2] = (uint8_t)generator->state;
    frame.data[3] = generator->fault_flags;
    frame.data[4] = (uint8_t)(generator->sequence & 0xffu);
    frame.data[5] = (uint8_t)((generator->sequence >> 8) & 0xffu);
    frame.data[7] = checksum(&frame);
    return frame;
}

void rf_generator_node_task(void *argument)
{
    (void)argument;

    ecd_rf_generator_t generator;
    ecd_rf_generator_init(&generator);
    ecd_rf_generator_apply_rpdo(&generator, 1u, 600u, 80u, ECD_RF_MODE_DELIVERED);

    for (uint8_t tick = 0; tick < 8u; ++tick) {
        ecd_rf_generator_cycle(&generator);
        (void)ecd_rf_generator_make_power_tpdo(&generator);
        (void)ecd_rf_generator_make_status_tpdo(&generator);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}
