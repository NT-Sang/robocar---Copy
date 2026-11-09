#include "motor_driver.h"

#include <stdbool.h>
#include <stdlib.h>

#include "app_config.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/portmacro.h"

#define MOTOR_PWM_FREQUENCY_HZ 20000
#define MOTOR_PWM_RESOLUTION   LEDC_TIMER_10_BIT
#define MOTOR_PWM_MAX_DUTY     1023

static const char *TAG = "MOTOR";
static portMUX_TYPE s_motor_mux = portMUX_INITIALIZER_UNLOCKED;
static bool s_stop_latched = true;

static esp_err_t set_duty(ledc_channel_t channel, int16_t speed_permille)
{
    const uint32_t duty =
        ((uint32_t)abs(speed_permille) * MOTOR_PWM_MAX_DUTY) / 1000U;
    esp_err_t err = ledc_set_duty(LEDC_LOW_SPEED_MODE, channel, duty);
    if (err != ESP_OK)
    {
        return err;
    }
    return ledc_update_duty(LEDC_LOW_SPEED_MODE, channel);
}

static void preserve_first_error(esp_err_t *result, esp_err_t candidate)
{
    if (*result == ESP_OK && candidate != ESP_OK)
    {
        *result = candidate;
    }
}

esp_err_t motor_driver_init(void)
{
    gpio_config_t output_config = {
        .pin_bit_mask = (1ULL << GPIO_MOTOR_LEFT_IN1) |
                        (1ULL << GPIO_MOTOR_LEFT_IN2) |
                        (1ULL << GPIO_MOTOR_RIGHT_IN1) |
                        (1ULL << GPIO_MOTOR_RIGHT_IN2) |
                        (1ULL << GPIO_MOTOR_STBY),
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_ENABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };

    ESP_RETURN_ON_ERROR(gpio_config(&output_config), TAG, "motor GPIO setup failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MOTOR_STBY, 0), TAG, "cannot disable driver");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MOTOR_LEFT_IN1, 0), TAG, "cannot set motor direction");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MOTOR_LEFT_IN2, 0), TAG, "cannot set motor direction");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MOTOR_RIGHT_IN1, 0), TAG, "cannot set motor direction");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MOTOR_RIGHT_IN2, 0), TAG, "cannot set motor direction");
    gpio_config_t marker_config = {
        .pin_bit_mask = 1ULL << GPIO_MARK_C,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&marker_config), TAG, "marker C setup failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(GPIO_MARK_C, 0), TAG, "marker C low failed");

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .duty_resolution = MOTOR_PWM_RESOLUTION,
        .timer_num = LEDC_TIMER_0,
        .freq_hz = MOTOR_PWM_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "PWM timer setup failed");

    ledc_channel_config_t channels[] = {
        {
            .gpio_num = GPIO_MOTOR_LEFT_PWM,
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = LEDC_CHANNEL_0,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
            .hpoint = 0,
        },
        {
            .gpio_num = GPIO_MOTOR_RIGHT_PWM,
            .speed_mode = LEDC_LOW_SPEED_MODE,
            .channel = LEDC_CHANNEL_1,
            .intr_type = LEDC_INTR_DISABLE,
            .timer_sel = LEDC_TIMER_0,
            .duty = 0,
            .hpoint = 0,
        },
    };

    for (size_t i = 0; i < sizeof(channels) / sizeof(channels[0]); ++i)
    {
        ESP_RETURN_ON_ERROR(ledc_channel_config(&channels[i]), TAG, "PWM channel setup failed");
    }

    portENTER_CRITICAL(&s_motor_mux);
    s_stop_latched = false;
    portEXIT_CRITICAL(&s_motor_mux);

    ESP_LOGI(TAG, "TB6612FNG initialized; STBY held low");
    return ESP_OK;
}

esp_err_t motor_driver_set(const motor_command_t *command)
{
    if (command == NULL)
    {
        return ESP_ERR_INVALID_ARG;
    }

    int16_t left = command->left_permille;
    int16_t right = command->right_permille;

    if (left > ROBOCAR_MOTOR_MAX_PERMILLE)
    {
        left = ROBOCAR_MOTOR_MAX_PERMILLE;
    }
    else if (left < -ROBOCAR_MOTOR_MAX_PERMILLE)
    {
        left = -ROBOCAR_MOTOR_MAX_PERMILLE;
    }
    if (right > ROBOCAR_MOTOR_MAX_PERMILLE)
    {
        right = ROBOCAR_MOTOR_MAX_PERMILLE;
    }
    else if (right < -ROBOCAR_MOTOR_MAX_PERMILLE)
    {
        right = -ROBOCAR_MOTOR_MAX_PERMILLE;
    }

    esp_err_t err = ESP_OK;
    portENTER_CRITICAL(&s_motor_mux);
    if (!s_stop_latched)
    {
        err = gpio_set_level(GPIO_MOTOR_LEFT_IN1, left > 0);
        if (err == ESP_OK) err = gpio_set_level(GPIO_MOTOR_LEFT_IN2, left < 0);
        if (err == ESP_OK) err = gpio_set_level(GPIO_MOTOR_RIGHT_IN1, right > 0);
        if (err == ESP_OK) err = gpio_set_level(GPIO_MOTOR_RIGHT_IN2, right < 0);
        if (err == ESP_OK) err = set_duty(LEDC_CHANNEL_0, left);
        if (err == ESP_OK) err = set_duty(LEDC_CHANNEL_1, right);
        if (err == ESP_OK)
        {
            err = gpio_set_level(GPIO_MOTOR_STBY, left != 0 || right != 0);
        }
        if (err != ESP_OK)
        {
            s_stop_latched = true;
            gpio_set_level(GPIO_MOTOR_STBY, 0);
        }
    }
    portEXIT_CRITICAL(&s_motor_mux);

    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Motor output update failed: %s", esp_err_to_name(err));
    }
    return err;
}

esp_err_t motor_driver_emergency_stop(void)
{
    esp_err_t err = ESP_OK;
    portENTER_CRITICAL(&s_motor_mux);
    s_stop_latched = true;
    preserve_first_error(&err, gpio_set_level(GPIO_MOTOR_STBY, 0));
    preserve_first_error(&err, set_duty(LEDC_CHANNEL_0, 0));
    preserve_first_error(&err, set_duty(LEDC_CHANNEL_1, 0));
    preserve_first_error(&err, gpio_set_level(GPIO_MOTOR_LEFT_IN1, 0));
    preserve_first_error(&err, gpio_set_level(GPIO_MOTOR_LEFT_IN2, 0));
    preserve_first_error(&err, gpio_set_level(GPIO_MOTOR_RIGHT_IN1, 0));
    preserve_first_error(&err, gpio_set_level(GPIO_MOTOR_RIGHT_IN2, 0));
    preserve_first_error(&err, gpio_set_level(GPIO_MARK_C, 1));
    preserve_first_error(&err, gpio_set_level(GPIO_MARK_C, 0));
    portEXIT_CRITICAL(&s_motor_mux);

    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Emergency stop output update failed: %s", esp_err_to_name(err));
    }
    return err;
}

void motor_driver_clear_stop_latch(void)
{
    portENTER_CRITICAL(&s_motor_mux);
    s_stop_latched = false;
    portEXIT_CRITICAL(&s_motor_mux);
}
