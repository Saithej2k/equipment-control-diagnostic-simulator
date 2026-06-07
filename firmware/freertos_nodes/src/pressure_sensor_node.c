#include "node_contract.h"
#include "rtos_compat.h"

void pressure_sensor_node_task(void *argument)
{
    (void)argument;

    ecd_node_context_t node;
    ecd_node_init_context(&node, ECD_NODE_PRESSURE, ECD_KIND_PRESSURE_SENSOR, 160.0f);

    for (uint8_t tick = 0; tick < 4u; ++tick) {
        ecd_node_sample(&node, 0.55f);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

