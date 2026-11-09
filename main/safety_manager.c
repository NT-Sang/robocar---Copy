#include "safety_manager.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

#define SAFETY_HEARTBEAT_TIMEOUT_US   20000ULL
#define SENSOR_HEARTBEAT_TIMEOUT_US  200000ULL
#define OBSTACLE_HEARTBEAT_TIMEOUT_US 200000ULL
#define MOTOR_HEARTBEAT_TIMEOUT_US    40000ULL

static const char *TAG = "SAFETY_MGR";

typedef struct
{
    int64_t last_time_us;
    bool registered;
} heartbeat_info_t;

static heartbeat_info_t s_heartbeats[HB_MAX];
static system_state_t s_state = SYSTEM_INIT;
static safety_reason_t s_reason = SAFETY_REASON_NONE;
static EventGroupHandle_t s_event_group;
static bool s_recovery_allowed;
static bool s_reset_requested;
static bool s_initialization_complete;
static portMUX_TYPE s_safety_mux = portMUX_INITIALIZER_UNLOCKED;

static const int64_t s_heartbeat_timeouts_us[HB_MAX] = {
    SAFETY_HEARTBEAT_TIMEOUT_US,
    SENSOR_HEARTBEAT_TIMEOUT_US,
    OBSTACLE_HEARTBEAT_TIMEOUT_US,
    MOTOR_HEARTBEAT_TIMEOUT_US,
};

static bool heartbeat_timed_out(int64_t now_us)
{
    for (int i = 0; i < HB_MAX; ++i)
    {
        if (s_heartbeats[i].registered &&
            now_us - s_heartbeats[i].last_time_us >
                s_heartbeat_timeouts_us[i])
        {
            return true;
        }
    }

    return false;
}

esp_err_t safety_manager_init(void)
{
    s_event_group = xEventGroupCreate();
    if (s_event_group == NULL)
    {
        ESP_LOGE(TAG, "Cannot create safety event group");
        return ESP_ERR_NO_MEM;
    }

    portENTER_CRITICAL(&s_safety_mux);
    for (int i = 0; i < HB_MAX; ++i)
    {
        s_heartbeats[i] = (heartbeat_info_t){0};
    }
    s_state = SYSTEM_INIT;
    s_reason = SAFETY_REASON_NONE;
    s_recovery_allowed = false;
    s_reset_requested = false;
    s_initialization_complete = false;
    portEXIT_CRITICAL(&s_safety_mux);

    ESP_LOGI(TAG, "Safety manager initialized; motor output remains disabled");
    return ESP_OK;
}

void safety_heartbeat_report(heartbeat_id_t id)
{
    if (id < 0 || id >= HB_MAX)
    {
        return;
    }

    const int64_t now_us = esp_timer_get_time();
    portENTER_CRITICAL(&s_safety_mux);
    s_heartbeats[id].last_time_us = now_us;
    s_heartbeats[id].registered = true;
    portEXIT_CRITICAL(&s_safety_mux);
}

void safety_manager_mark_ready(void)
{
    portENTER_CRITICAL(&s_safety_mux);
    s_initialization_complete = true;
    portEXIT_CRITICAL(&s_safety_mux);
}

void safety_manager_enter_fault(safety_reason_t reason)
{
    portENTER_CRITICAL(&s_safety_mux);
    s_state = SYSTEM_FAULT;
    s_reason = reason;
    s_reset_requested = false;
    portEXIT_CRITICAL(&s_safety_mux);

    ESP_LOGE(TAG, "FAULT: reason=%d", (int)reason);
}

bool safety_manager_start(void)
{
    bool started = false;

    portENTER_CRITICAL(&s_safety_mux);
    if (s_state == SYSTEM_READY && s_recovery_allowed)
    {
        s_state = SYSTEM_RUNNING;
        s_reason = SAFETY_REASON_NONE;
        started = true;
    }
    portEXIT_CRITICAL(&s_safety_mux);

    if (started)
    {
        ESP_LOGI(TAG, "READY -> RUNNING");
    }
    return started;
}

bool safety_manager_request_stop(safety_reason_t reason)
{
    bool newly_stopped = false;

    portENTER_CRITICAL(&s_safety_mux);
    if (s_state != SYSTEM_SAFE_STOP && s_state != SYSTEM_FAULT)
    {
        s_state = SYSTEM_SAFE_STOP;
        s_reason = reason;
        s_reset_requested = false;
        newly_stopped = true;
    }
    portEXIT_CRITICAL(&s_safety_mux);

    if (newly_stopped)
    {
        ESP_LOGW(TAG, "SAFE_STOP: reason=%d", (int)reason);
    }
    return newly_stopped;
}

void safety_manager_request_reset(void)
{
    portENTER_CRITICAL(&s_safety_mux);
    if (s_state == SYSTEM_SAFE_STOP)
    {
        s_reset_requested = true;
    }
    portEXIT_CRITICAL(&s_safety_mux);
}

void safety_manager_set_recovery_allowed(bool allowed)
{
    portENTER_CRITICAL(&s_safety_mux);
    s_recovery_allowed = allowed;
    portEXIT_CRITICAL(&s_safety_mux);
}

bool safety_manager_monitor(void)
{
    const int64_t now_us = esp_timer_get_time();
    bool newly_stopped = false;
    bool newly_ready = false;

    portENTER_CRITICAL(&s_safety_mux);
    const bool task_timeout = heartbeat_timed_out(now_us);
    if (s_state == SYSTEM_INIT && s_initialization_complete &&
        s_recovery_allowed && !task_timeout)
    {
        s_state = SYSTEM_READY;
        newly_ready = true;
    }
    else if (s_state != SYSTEM_SAFE_STOP && s_state != SYSTEM_FAULT &&
             task_timeout)
    {
        s_state = SYSTEM_SAFE_STOP;
        s_reason = SAFETY_REASON_HEARTBEAT_TIMEOUT;
        s_reset_requested = false;
        newly_stopped = true;
    }
    portEXIT_CRITICAL(&s_safety_mux);

    if (newly_stopped)
    {
        ESP_LOGE(TAG, "SAFE_STOP: task heartbeat timeout");
    }
    if (newly_ready)
    {
        ESP_LOGI(TAG, "INIT -> READY (sensor and tasks healthy)");
    }

    if (s_event_group != NULL)
    {
        const system_state_t state = safety_get_state();
        const EventBits_t state_bits =
            state == SYSTEM_READY ? SYSTEM_READY_BIT :
            state == SYSTEM_RUNNING ? SYSTEM_RUNNING_BIT :
            state == SYSTEM_SAFE_STOP ? SAFE_STOP_REQUEST_BIT :
            state == SYSTEM_FAULT ? FAULT_LATCHED_BIT : 0;
        xEventGroupClearBits(
            s_event_group,
            SAFE_STOP_REQUEST_BIT | SYSTEM_READY_BIT |
                SYSTEM_RUNNING_BIT | FAULT_LATCHED_BIT);
        if (state_bits != 0)
        {
            xEventGroupSetBits(s_event_group, state_bits);
        }
    }

    return newly_stopped;
}

bool safety_manager_try_reset(void)
{
    const int64_t now_us = esp_timer_get_time();
    bool reset = false;

    portENTER_CRITICAL(&s_safety_mux);
    if (s_state == SYSTEM_SAFE_STOP && s_reset_requested &&
        s_recovery_allowed && !heartbeat_timed_out(now_us))
    {
        s_state = SYSTEM_READY;
        s_reason = SAFETY_REASON_NONE;
        s_reset_requested = false;
        reset = true;
    }
    portEXIT_CRITICAL(&s_safety_mux);

    if (reset)
    {
        ESP_LOGI(TAG, "SAFE_STOP -> READY (operator reset)");
    }
    return reset;
}

system_state_t safety_get_state(void)
{
    system_state_t state;

    portENTER_CRITICAL(&s_safety_mux);
    state = s_state;
    portEXIT_CRITICAL(&s_safety_mux);

    return state;
}

safety_reason_t safety_get_reason(void)
{
    safety_reason_t reason;

    portENTER_CRITICAL(&s_safety_mux);
    reason = s_reason;
    portEXIT_CRITICAL(&s_safety_mux);

    return reason;
}

EventGroupHandle_t safety_get_event_group(void)
{
    return s_event_group;
}
