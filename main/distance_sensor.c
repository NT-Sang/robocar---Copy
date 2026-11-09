#include "distance_sensor.h"

#include "app_config.h"
#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/portmacro.h"

static const char *TAG = "SENSOR";
static QueueHandle_t s_sample_queue;
static TaskHandle_t s_obstacle_task;
static portMUX_TYPE s_sensor_mux = portMUX_INITIALIZER_UNLOCKED;
static uint32_t s_echo_rise_us;
static uint32_t s_active_sequence;
static uint32_t s_overflow_count;
static bool s_measurement_active;

static void record_queue_overflow(void)
{
    portENTER_CRITICAL(&s_sensor_mux);
    ++s_overflow_count;
    portEXIT_CRITICAL(&s_sensor_mux);
}

static void IRAM_ATTR record_queue_overflow_from_isr(void)
{
    portENTER_CRITICAL_ISR(&s_sensor_mux);
    ++s_overflow_count;
    portEXIT_CRITICAL_ISR(&s_sensor_mux);
}

static void IRAM_ATTR echo_isr(void *arg)
{
    (void)arg;
    const int64_t event_us = esp_timer_get_time();
    const uint32_t now_us = (uint32_t)event_us;

    if (gpio_get_level(GPIO_SENSOR_ECHO) != 0)
    {
        portENTER_CRITICAL_ISR(&s_sensor_mux);
        if (s_measurement_active)
        {
            s_echo_rise_us = now_us;
        }
        portEXIT_CRITICAL_ISR(&s_sensor_mux);
        return;
    }

    distance_sample_t sample = {0};
    bool completed = false;
    portENTER_CRITICAL_ISR(&s_sensor_mux);
    if (s_measurement_active && s_echo_rise_us != 0U)
    {
        sample.seq = s_active_sequence;
        sample.t_event_us = event_us;
        sample.echo_pulse_us = now_us - s_echo_rise_us;
        sample.status =
            sample.echo_pulse_us <= ROBOCAR_SENSOR_TIMEOUT_MS * 1000U
                ? SENSOR_VALID
                : SENSOR_TIMEOUT;
        s_measurement_active = false;
        completed = true;
    }
    portEXIT_CRITICAL_ISR(&s_sensor_mux);

    if (!completed)
    {
        return;
    }

    gpio_set_level(GPIO_MARK_A, 1);
    BaseType_t higher_priority_task_woken = pdFALSE;
    if (xQueueSendFromISR(s_sample_queue, &sample, &higher_priority_task_woken) != pdTRUE)
    {
        record_queue_overflow_from_isr();
    }
    if (s_obstacle_task != NULL)
    {
        vTaskNotifyGiveFromISR(s_obstacle_task, &higher_priority_task_woken);
    }
    gpio_set_level(GPIO_MARK_A, 0);

    if (higher_priority_task_woken == pdTRUE)
    {
        portYIELD_FROM_ISR();
    }
}

esp_err_t distance_sensor_init(QueueHandle_t sample_queue)
{
    if (sample_queue == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }
    s_sample_queue = sample_queue;

    gpio_config_t trigger_config = {
        .pin_bit_mask = 1ULL << GPIO_SENSOR_TRIGGER,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&trigger_config), "SENSOR", "trigger setup failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_SENSOR_TRIGGER, 0), "SENSOR", "trigger low failed");

    gpio_config_t echo_config = {
        .pin_bit_mask = 1ULL << GPIO_SENSOR_ECHO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&echo_config), "SENSOR", "echo setup failed");

    gpio_config_t marker_config = {
        .pin_bit_mask = 1ULL << GPIO_MARK_A,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&marker_config), "SENSOR", "marker A setup failed");
    ESP_RETURN_ON_ERROR(gpio_install_isr_service(0), "SENSOR", "ISR service install failed");
    ESP_RETURN_ON_ERROR(
        gpio_isr_handler_add(GPIO_SENSOR_ECHO, echo_isr, NULL),
        "SENSOR",
        "echo ISR install failed");

    return ESP_OK;
}

void distance_sensor_set_obstacle_task(TaskHandle_t task)
{
    s_obstacle_task = task;
}

esp_err_t distance_sensor_start_measurement(uint32_t sequence)
{
    portENTER_CRITICAL(&s_sensor_mux);
    s_active_sequence = sequence;
    s_echo_rise_us = 0U;
    s_measurement_active = true;
    portEXIT_CRITICAL(&s_sensor_mux);

    esp_err_t err = gpio_set_level(GPIO_SENSOR_TRIGGER, 1);
    if (err == ESP_OK)
    {
        esp_rom_delay_us(10);
    }
    const esp_err_t low_err = gpio_set_level(GPIO_SENSOR_TRIGGER, 0);
    if (err == ESP_OK)
    {
        err = low_err;
    }
    if (err == ESP_OK)
    {
        return ESP_OK;
    }

    distance_sample_t sample = {
        .seq = sequence,
        .t_event_us = esp_timer_get_time(),
        .status = SENSOR_INVALID,
    };
    portENTER_CRITICAL(&s_sensor_mux);
    s_measurement_active = false;
    portEXIT_CRITICAL(&s_sensor_mux);

    if (xQueueSend(s_sample_queue, &sample, 0) != pdTRUE)
    {
        record_queue_overflow();
    }
    if (s_obstacle_task != NULL)
    {
        xTaskNotifyGive(s_obstacle_task);
    }
    ESP_LOGE(TAG, "Failed to trigger distance measurement: %s", esp_err_to_name(err));
    return err;
}

void distance_sensor_timeout_if_pending(void)
{
    distance_sample_t sample = {0};
    bool timed_out = false;

    portENTER_CRITICAL(&s_sensor_mux);
    if (s_measurement_active)
    {
        sample.seq = s_active_sequence;
        sample.t_event_us = esp_timer_get_time();
        sample.status = SENSOR_TIMEOUT;
        s_measurement_active = false;
        timed_out = true;
    }
    portEXIT_CRITICAL(&s_sensor_mux);

    if (!timed_out)
    {
        return;
    }

    if (xQueueSend(s_sample_queue, &sample, 0) != pdTRUE)
    {
        record_queue_overflow();
    }
    if (s_obstacle_task != NULL)
    {
        xTaskNotifyGive(s_obstacle_task);
    }
}

uint32_t distance_sensor_overflow_count(void)
{
    uint32_t count;
    portENTER_CRITICAL(&s_sensor_mux);
    count = s_overflow_count;
    portEXIT_CRITICAL(&s_sensor_mux);
    return count;
}
