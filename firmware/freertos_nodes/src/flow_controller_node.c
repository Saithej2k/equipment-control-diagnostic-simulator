#include "node_contract.h"
#include "rtos_compat.h"

void flow_controller_node_task(void *argument)
{
    (void)argument;

    ecd_node_context_t node;
    ecd_node_init_context(&node, ECD_NODE_FLOW, ECD_KIND_FLOW_CONTROLLER, 4.5f);

    for (uint8_t tick = 0; tick < 4u; ++tick) {
        ecd_node_sample(&node, 0.32f);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

