#pragma once

#include <stdint.h>

typedef void *TaskHandle_t;
typedef int BaseType_t;
typedef void (*TaskFunction_t)(void *);

BaseType_t xTaskCreate(TaskFunction_t task, const char *name, uint32_t stack_size,
                       void *argument, unsigned priority, TaskHandle_t *created_task);
void vTaskDelay(uint32_t ticks);
void vTaskDelete(TaskHandle_t task);
