#pragma once
#include <cstdint>
typedef void* esp_timer_handle_t;
typedef enum { ESP_TIMER_TASK } esp_timer_dispatch_t;
typedef struct { void (*callback)(void*); void* arg; esp_timer_dispatch_t dispatch_method; const char* name; bool skip_unhandled_events; } esp_timer_create_args_t;
inline void (*stubTimerCb)(void*) = nullptr;   // para que las pruebas disparen el temporizador
inline int esp_timer_create(const esp_timer_create_args_t* a, esp_timer_handle_t*) { stubTimerCb = a->callback; return 0; }
inline int esp_timer_start_periodic(esp_timer_handle_t, uint64_t) { return 0; }
