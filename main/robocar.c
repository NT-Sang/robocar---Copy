#include <stdio.h>
#include <string.h>

#include "app_config.h"
#include "app_types.h"
#include "distance_sensor.h"
#include "motor_driver.h"
#include "safety_manager.h"

#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define OBSTACLE_DEADLINE_US 20000ULL
#define CLEAR_SAMPLES_REQUIRED 2U

static const char *TAG = "ROBOCAR";
static QueueHandle_t s_sensor_queue;
static QueueHandle_t s_navigation_queue;
static QueueHandle_t s_motor_queue;
static QueueHandle_t s_telemetry_queue;
static volatile uint32_t s_telemetry_queue_drops;
static uint32_t s_run_id = 1U;

static void publish_record(
    const char *task,
    const char *event,
    uint64_t release_us,
    uint64_t start_us,
    uint64_t finish_us,
    uint64_t deadline_us,
    uint8_t miss,
    uint32_t distance_mm,
    int16_t speed_permille)
{
    telemetry_record_t record = {
        .run_id = s_run_id,
        .timestamp_us = finish_us,
        .release_us = release_us,
        .start_us = start_us,
        .finish_us = finish_us,
        .deadline_us = deadline_us,
        .miss = miss,
        .distance_mm = distance_mm,
        .speed_permille = speed_permille,
        .sensor_queue_depth = (uint32_t)uxQueueMessagesWaiting(s_sensor_queue),
        .sensor_queue_drops = distance_sensor_overflow_count(),
        .telemetry_queue_drops = s_telemetry_queue_drops,
    };
    snprintf(record.task, sizeof(record.task), "%s", task);
    snprintf(record.event, sizeof(record.event), "%s", event);

    if (xQueueSend(s_telemetry_queue, &record, 0) != pdTRUE)
    {
        ++s_telemetry_queue_drops;
    }
}

static void emergency_stop(safety_reason_t reason)
{
    if (reason == SAFETY_REASON_MOTOR_FAILURE)
    {
        safety_manager_enter_fault(reason);
    }
    else
    {
        safety_manager_request_stop(reason);
    }
    if (motor_driver_emergency_stop() != ESP_OK)
    {
        safety_manager_enter_fault(SAFETY_REASON_MOTOR_FAILURE);
    }
}

static void SafetyTask(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(ROBOCAR_SAFETY_PERIOD_MS);

    for (;;)
    {
        safety_heartbeat_report(HB_SAFETY);
        if (safety_manager_monitor())
        {
            emergency_stop(SAFETY_REASON_HEARTBEAT_TIMEOUT);
        }
        if (safety_manager_try_reset())
        {
            motor_driver_clear_stop_latch();
        }
        vTaskDelayUntil(&last_wake, period);
    }
}

static void SensorTask(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(ROBOCAR_SENSOR_PERIOD_MS);
    const TickType_t echo_timeout = pdMS_TO_TICKS(ROBOCAR_SENSOR_TIMEOUT_MS);
    uint32_t sequence = 0;

    for (;;)
    {
        safety_heartbeat_report(HB_SENSOR);
        if (distance_sensor_start_measurement(++sequence) != ESP_OK)
        {
            emergency_stop(SAFETY_REASON_SENSOR_FAILURE);
        }
        vTaskDelay(echo_timeout);
        distance_sensor_timeout_if_pending();
        vTaskDelayUntil(&last_wake, period);
    }
}

static void process_obstacle_sample(
    distance_sample_t *sample,
    uint32_t *consecutive_timeouts,
    uint32_t *consecutive_clear,
    uint64_t *first_invalid_us)
{
    const uint64_t start_us = (uint64_t)esp_timer_get_time();
    gpio_set_level(GPIO_MARK_B, 1);
    bool stopped = false;

    if (sample->status == SENSOR_VALID)
    {
        sample->distance_mm = (sample->echo_pulse_us * 343U) / 2000U;
        if (sample->distance_mm < ROBOCAR_SENSOR_MIN_MM ||
            sample->distance_mm > ROBOCAR_SENSOR_MAX_MM)
        {
            sample->status = SENSOR_OUT_OF_RANGE;
        }
    }

    if (sample->status == SENSOR_VALID)
    {
        *consecutive_timeouts = 0;
        *first_invalid_us = 0;
        if (sample->distance_mm > ROBOCAR_OBSTACLE_RESUME_MM)
        {
            if (*consecutive_clear < CLEAR_SAMPLES_REQUIRED)
            {
                ++(*consecutive_clear);
            }
        }
        else
        {
            *consecutive_clear = 0;
        }
        safety_manager_set_recovery_allowed(
            *consecutive_clear >= CLEAR_SAMPLES_REQUIRED);

        if (sample->distance_mm <= ROBOCAR_OBSTACLE_STOP_MM)
        {
            emergency_stop(SAFETY_REASON_OBSTACLE);
            stopped = true;
        }
    }
    else
    {
        *consecutive_clear = 0;
        safety_manager_set_recovery_allowed(false);
        if (*consecutive_timeouts == 0)
        {
            *first_invalid_us = (uint64_t)sample->t_event_us;
        }
        ++(*consecutive_timeouts);
        if (*consecutive_timeouts >= ROBOCAR_SENSOR_TIMEOUT_COUNT)
        {
            emergency_stop(SAFETY_REASON_SENSOR_TIMEOUT);
            stopped = true;
        }
    }

    const uint64_t finish_us = (uint64_t)esp_timer_get_time();
    gpio_set_level(GPIO_MARK_B, 0);

    const uint64_t release_us =
        *consecutive_timeouts >= ROBOCAR_SENSOR_TIMEOUT_COUNT
            ? *first_invalid_us
            : (uint64_t)sample->t_event_us;
    const uint64_t deadline_us =
        release_us +
        (*consecutive_timeouts >= ROBOCAR_SENSOR_TIMEOUT_COUNT
             ? (uint64_t)ROBOCAR_SENSOR_PERIOD_MS *
                   ROBOCAR_SENSOR_TIMEOUT_COUNT * 1000ULL +
                   10000ULL
             : OBSTACLE_DEADLINE_US);
    const uint8_t deadline_miss =
        release_us > 0 && finish_us > deadline_us;

    publish_record(
        "obstacle",
        stopped ? "stop" : "sample",
        release_us,
        start_us,
        finish_us,
        deadline_us,
        deadline_miss,
        sample->distance_mm,
        0);

    if (deadline_miss && safety_get_state() == SYSTEM_RUNNING)
    {
        emergency_stop(SAFETY_REASON_DEADLINE_MISS);
    }
}

static void ObstacleTask(void *arg)
{
    (void)arg;
    distance_sample_t sample;
    uint32_t consecutive_timeouts = 0;
    uint32_t consecutive_clear = 0;
    uint64_t first_invalid_us = 0;

    for (;;)
    {
        safety_heartbeat_report(HB_OBSTACLE);
        if (ulTaskNotifyTake(
                pdTRUE,
                pdMS_TO_TICKS(ROBOCAR_SENSOR_PERIOD_MS * 2)) == 0)
        {
            continue;
        }

        while (xQueueReceive(s_sensor_queue, &sample, 0) == pdTRUE)
        {
            process_obstacle_sample(
                &sample,
                &consecutive_timeouts,
                &consecutive_clear,
                &first_invalid_us);
        }

        if (distance_sensor_overflow_count() >= 3U)
        {
            emergency_stop(SAFETY_REASON_QUEUE_OVERFLOW);
        }
    }
}

static void MotorControlTask(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(ROBOCAR_MOTOR_PERIOD_MS);
    motor_command_t current_command = {0, 0};
    uint64_t next_release_us = (uint64_t)esp_timer_get_time();

    for (;;)
    {
        const uint64_t start_us = (uint64_t)esp_timer_get_time();
        const uint64_t release_us = next_release_us;
        next_release_us += (uint64_t)ROBOCAR_MOTOR_PERIOD_MS * 1000ULL;
        safety_heartbeat_report(HB_MOTOR);

        motor_command_t new_command;
        if (xQueueReceive(s_motor_queue, &new_command, 0) == pdTRUE)
        {
            current_command = new_command;
        }

        if (safety_get_state() == SYSTEM_RUNNING)
        {
            if (motor_driver_set(&current_command) != ESP_OK)
            {
                emergency_stop(SAFETY_REASON_MOTOR_FAILURE);
            }
        }
        else
        {
            current_command = (motor_command_t){0, 0};
            if (motor_driver_set(&current_command) != ESP_OK)
            {
                emergency_stop(SAFETY_REASON_MOTOR_FAILURE);
            }
        }

        const uint64_t finish_us = (uint64_t)esp_timer_get_time();
        const uint64_t deadline_us =
            release_us + (uint64_t)ROBOCAR_MOTOR_PERIOD_MS * 1000ULL;
        const uint8_t missed = finish_us > deadline_us;

        publish_record(
            "motor",
            "finish",
            release_us,
            start_us,
            finish_us,
            deadline_us,
            missed,
            0,
            current_command.left_permille);

        if (missed && safety_get_state() == SYSTEM_RUNNING)
        {
            emergency_stop(SAFETY_REASON_DEADLINE_MISS);
        }

        vTaskDelayUntil(&last_wake, period);
    }
}

static void NavigationTask(void *arg)
{
    (void)arg;
    motor_command_t requested_command;

    for (;;)
    {
        if (xQueueReceive(
                s_navigation_queue,
                &requested_command,
                pdMS_TO_TICKS(50)) == pdTRUE &&
            safety_get_state() == SYSTEM_RUNNING)
        {
            if (xQueueOverwrite(s_motor_queue, &requested_command) != pdPASS)
            {
                emergency_stop(SAFETY_REASON_QUEUE_OVERFLOW);
            }
        }
    }
}

static void CommandTask(void *arg)
{
    (void)arg;
    char line[48];

    printf("Commands: start, stop, reset, forward, reverse, left, right\n");

    for (;;)
    {
        if (fgets(line, sizeof(line), stdin) == NULL)
        {
            vTaskDelay(pdMS_TO_TICKS(100));
            continue;
        }

        line[strcspn(line, "\r\n")] = '\0';

        if (strcmp(line, "stop") == 0)
        {
            emergency_stop(SAFETY_REASON_OPERATOR);
            continue;
        }
        if (strcmp(line, "reset") == 0)
        {
            safety_manager_request_reset();
            continue;
        }

        motor_command_t command;
        if (strcmp(line, "start") == 0)
        {
            if (!safety_manager_start())
            {
                ESP_LOGW(TAG, "Start rejected: require READY and two clear sensor samples");
                continue;
            }
            command = (motor_command_t){
                ROBOCAR_MOTOR_MAX_PERMILLE,
                ROBOCAR_MOTOR_MAX_PERMILLE,
            };
        }
        else if (strcmp(line, "forward") == 0)
        {
            if (safety_get_state() == SYSTEM_READY)
            {
                if (!safety_manager_start())
                {
                    ESP_LOGW(TAG, "Forward rejected: sensor is not clear");
                    continue;
                }
            }
            else if (safety_get_state() != SYSTEM_RUNNING)
            {
                ESP_LOGW(TAG, "Forward rejected: system is not ready");
                continue;
            }
            command = (motor_command_t){
                ROBOCAR_MOTOR_MAX_PERMILLE,
                ROBOCAR_MOTOR_MAX_PERMILLE,
            };
        }
        else if (strcmp(line, "reverse") == 0)
        {
            command = (motor_command_t){
                -ROBOCAR_MOTOR_MAX_PERMILLE / 2,
                -ROBOCAR_MOTOR_MAX_PERMILLE / 2,
            };
        }
        else if (strcmp(line, "left") == 0)
        {
            command = (motor_command_t){
                -ROBOCAR_MOTOR_MAX_PERMILLE / 2,
                ROBOCAR_MOTOR_MAX_PERMILLE / 2,
            };
        }
        else if (strcmp(line, "right") == 0)
        {
            command = (motor_command_t){
                ROBOCAR_MOTOR_MAX_PERMILLE / 2,
                -ROBOCAR_MOTOR_MAX_PERMILLE / 2,
            };
        }
        else
        {
            ESP_LOGW(TAG, "Unknown command");
            continue;
        }

        if (safety_get_state() != SYSTEM_RUNNING)
        {
            ESP_LOGW(TAG, "Movement rejected: system is not RUNNING");
            continue;
        }

        if (xQueueOverwrite(s_navigation_queue, &command) != pdPASS)
        {
            emergency_stop(SAFETY_REASON_QUEUE_OVERFLOW);
        }
    }
}

static void TelemetryTask(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(ROBOCAR_TELEMETRY_PERIOD_MS);
    uint64_t next_release_us = (uint64_t)esp_timer_get_time();

    for (;;)
    {
        const uint64_t start_us = (uint64_t)esp_timer_get_time();
        const uint64_t release_us = next_release_us;
        next_release_us += (uint64_t)ROBOCAR_TELEMETRY_PERIOD_MS * 1000ULL;
        const uint64_t finish_us = (uint64_t)esp_timer_get_time();

        publish_record(
            "telemetry",
            "finish",
            release_us,
            start_us,
            finish_us,
            release_us + (uint64_t)ROBOCAR_TELEMETRY_PERIOD_MS * 1000ULL,
            finish_us > release_us + (uint64_t)ROBOCAR_TELEMETRY_PERIOD_MS * 1000ULL,
            0,
            0);

        vTaskDelayUntil(&last_wake, period);
    }
}

static void LoggerTask(void *arg)
{
    (void)arg;
    telemetry_record_t record;

    printf("run_id,timestamp_us,task,event,release_us,start_us,finish_us,deadline_us,miss,distance_mm,speed_permille,sensor_queue_depth,sensor_queue_drops,telemetry_queue_drops\n");
    for (;;)
    {
        if (xQueueReceive(s_telemetry_queue, &record, portMAX_DELAY) == pdTRUE)
        {
            printf(
                "%lu,%llu,%s,%s,%llu,%llu,%llu,%llu,%u,%lu,%d,%lu,%lu,%lu\n",
                (unsigned long)record.run_id,
                (unsigned long long)record.timestamp_us,
                record.task,
                record.event,
                (unsigned long long)record.release_us,
                (unsigned long long)record.start_us,
                (unsigned long long)record.finish_us,
                (unsigned long long)record.deadline_us,
                (unsigned int)record.miss,
                (unsigned long)record.distance_mm,
                (int)record.speed_permille,
                (unsigned long)record.sensor_queue_depth,
                (unsigned long)record.sensor_queue_drops,
                (unsigned long)record.telemetry_queue_drops);
            fflush(stdout);
        }
    }
}

static bool create_task(
    TaskFunction_t entry,
    const char *name,
    uint32_t stack_size,
    UBaseType_t priority,
    TaskHandle_t *task_handle)
{
    if (xTaskCreate(entry, name, stack_size, NULL, priority, task_handle) != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create task %s", name);
        motor_driver_emergency_stop();
        safety_manager_enter_fault(SAFETY_REASON_INIT_FAILURE);
        return false;
    }
    return true;
}

void app_main(void)
{
    ESP_ERROR_CHECK(safety_manager_init());

    esp_err_t err = motor_driver_init();
    if (err != ESP_OK)
    {
        safety_manager_enter_fault(SAFETY_REASON_INIT_FAILURE);
        ESP_LOGE(TAG, "Motor initialization failed: %s", esp_err_to_name(err));
        return;
    }
    gpio_config_t markers = {
        .pin_bit_mask = (1ULL << GPIO_MARK_B) | (1ULL << GPIO_MARK_C),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    err = gpio_config(&markers);
    if (err == ESP_OK)
    {
        err = gpio_set_level(GPIO_MARK_B, 0);
    }
    if (err == ESP_OK)
    {
        err = gpio_set_level(GPIO_MARK_C, 0);
    }
    if (err != ESP_OK)
    {
        motor_driver_emergency_stop();
        safety_manager_enter_fault(SAFETY_REASON_INIT_FAILURE);
        ESP_LOGE(TAG, "Marker GPIO initialization failed: %s", esp_err_to_name(err));
        return;
    }

    s_sensor_queue = xQueueCreate(SENSOR_QUEUE_LENGTH, sizeof(distance_sample_t));
    s_navigation_queue = xQueueCreate(MOTOR_COMMAND_QUEUE_LENGTH, sizeof(motor_command_t));
    s_motor_queue = xQueueCreate(MOTOR_COMMAND_QUEUE_LENGTH, sizeof(motor_command_t));
    s_telemetry_queue =
        xQueueCreate(TELEMETRY_QUEUE_LENGTH, sizeof(telemetry_record_t));
    if (s_sensor_queue == NULL || s_navigation_queue == NULL ||
        s_motor_queue == NULL || s_telemetry_queue == NULL)
    {
        motor_driver_emergency_stop();
        safety_manager_enter_fault(SAFETY_REASON_INIT_FAILURE);
        ESP_LOGE(TAG, "Cannot create application queues");
        return;
    }

    err = distance_sensor_init(s_sensor_queue);
    if (err != ESP_OK)
    {
        motor_driver_emergency_stop();
        safety_manager_enter_fault(SAFETY_REASON_INIT_FAILURE);
        ESP_LOGE(TAG, "Sensor initialization failed: %s", esp_err_to_name(err));
        return;
    }

    TaskHandle_t obstacle_task = NULL;
    if (!create_task(SafetyTask, "SafetyTask", TASK_STACK_SIZE_DEFAULT, 8, NULL) ||
        !create_task(
            ObstacleTask,
            "ObstacleTask",
            TASK_STACK_SIZE_DEFAULT,
            5,
            &obstacle_task))
    {
        return;
    }
    distance_sensor_set_obstacle_task(obstacle_task);

    if (!create_task(SensorTask, "SensorTask", TASK_STACK_SIZE_DEFAULT, 6, NULL) ||
        !create_task(MotorControlTask, "MotorControlTask", TASK_STACK_SIZE_DEFAULT, 6, NULL) ||
        !create_task(NavigationTask, "NavigationTask", TASK_STACK_SIZE_DEFAULT, 4, NULL) ||
        !create_task(CommandTask, "CommandTask", TASK_STACK_SIZE_DEFAULT, 3, NULL) ||
        !create_task(TelemetryTask, "TelemetryTask", TASK_STACK_SIZE_DEFAULT, 2, NULL) ||
        !create_task(LoggerTask, "LoggerTask", TASK_STACK_SIZE_DEFAULT, 1, NULL))
    {
        return;
    }

    safety_manager_mark_ready();
    ESP_LOGI(TAG, "Ready; motors remain stopped until a serial start command");
}
