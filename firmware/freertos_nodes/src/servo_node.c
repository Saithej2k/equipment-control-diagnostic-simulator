#include "node_contract.h"
#include "rtos_compat.h"

void servo_node_task(void *argument)
{
    (void)argument;

    ecd_node_context_t node;
    ecd_node_init_context(&node, ECD_NODE_SERVO, ECD_KIND_SERVO, 90.0f);

    for (uint8_t tick = 0; tick < 4u; ++tick) {
        ecd_node_sample(&node, 0.45f);
        vTaskDelay(pdMS_TO_TICKS(20u));
    }
}

