#pragma once
#include <cstdint>
typedef void* SemaphoreHandle_t; typedef void* TaskHandle_t; typedef uint32_t TickType_t; typedef int BaseType_t;
#define portMAX_DELAY 0xFFFFFFFF
#define pdMS_TO_TICKS(x) (x)
inline void vTaskDelay(TickType_t) {}
inline BaseType_t xTaskCreatePinnedToCore(void (*)(void*), const char*, uint32_t, void*, unsigned, TaskHandle_t*, int) { return 1; }
