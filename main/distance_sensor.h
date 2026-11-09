#ifndef DISTANCE_SENSOR_H
#define DISTANCE_SENSOR_H

#include "esp_err.h"
#include "app_types.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

esp_err_t distance_sensor_init(QueueHandle_t sample_queue);
void distance_sensor_set_obstacle_task(TaskHandle_t task);
esp_err_t distance_sensor_start_measurement(uint32_t sequence);
void distance_sensor_timeout_if_pending(void);
uint32_t distance_sensor_overflow_count(void);

#endif
