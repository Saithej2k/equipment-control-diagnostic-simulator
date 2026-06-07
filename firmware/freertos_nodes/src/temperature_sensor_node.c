#include "node_contract.h"
#include "rtos_compat.h"

void temperature_sensor_node_task(void *argument)
{
    (void)argument;

    ecd_node_context_t node;
    ecd_node_init_context(&node, ECD_NODE_TEMPERATURE, ECD_KIND_TEMPERATURE_SENSOR, 70.0f);

    for (uint8_t tick = 0; tick < 4u; ++tick) {
        ecd_node_sample(&node, 0.18f);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

