#include "node_contract.h"
#include "rtos_compat.h"

void pump_node_task(void *argument)
{
    (void)argument;

    ecd_node_context_t node;
    ecd_node_init_context(&node, ECD_NODE_PUMP, ECD_KIND_PUMP, 2400.0f);

    for (uint8_t tick = 0; tick < 4u; ++tick) {
        ecd_node_sample(&node, 0.28f);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

