#ifndef SAFETY_MANAGER_H
#define SAFETY_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#define SAFE_STOP_REQUEST_BIT  (1U << 0)
#define SYSTEM_READY_BIT       (1U << 1)
#define SYSTEM_RUNNING_BIT     (1U << 2)
#define FAULT_LATCHED_BIT      (1U << 3)

typedef enum
{
    SYSTEM_INIT = 0,
    SYSTEM_READY,
    SYSTEM_RUNNING,
    SYSTEM_SAFE_STOP,
    SYSTEM_FAULT
} system_state_t;

typedef enum
{
    SAFETY_REASON_NONE = 0,
    SAFETY_REASON_OBSTACLE,
    SAFETY_REASON_SENSOR_TIMEOUT,
    SAFETY_REASON_HEARTBEAT_TIMEOUT,
    SAFETY_REASON_OPERATOR,
    SAFETY_REASON_QUEUE_OVERFLOW,
    SAFETY_REASON_DEADLINE_MISS,
    SAFETY_REASON_SENSOR_FAILURE,
    SAFETY_REASON_MOTOR_FAILURE,
    SAFETY_REASON_INIT_FAILURE
} safety_reason_t;

typedef enum
{
    HB_SAFETY = 0,
    HB_SENSOR,
    HB_OBSTACLE,
    HB_MOTOR,
    HB_MAX
} heartbeat_id_t;

esp_err_t safety_manager_init(void);
void safety_heartbeat_report(heartbeat_id_t id);
void safety_manager_mark_ready(void);
void safety_manager_enter_fault(safety_reason_t reason);
bool safety_manager_start(void);
bool safety_manager_request_stop(safety_reason_t reason);
void safety_manager_request_reset(void);
void safety_manager_set_recovery_allowed(bool allowed);
bool safety_manager_monitor(void);
bool safety_manager_try_reset(void);
system_state_t safety_get_state(void);
safety_reason_t safety_get_reason(void);
EventGroupHandle_t safety_get_event_group(void);

#endif
