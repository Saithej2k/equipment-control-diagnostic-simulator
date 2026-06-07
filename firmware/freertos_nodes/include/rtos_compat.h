#ifndef ECD_RTOS_COMPAT_H
#define ECD_RTOS_COMPAT_H

#include <stdint.h>

#if defined(ECD_USE_FREERTOS)
#include "FreeRTOS.h"
#include "queue.h"
#include "task.h"
#else
typedef void *QueueHandle_t;
typedef void *TaskHandle_t;
typedef uint32_t TickType_t;

#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))

static inline void vTaskDelay(TickType_t ticks)
{
    (void)ticks;
}
#endif

#endif

