#ifndef MOTOR_DRIVER_H
#define MOTOR_DRIVER_H

#include "esp_err.h"
#include "app_types.h"

esp_err_t motor_driver_init(void);
esp_err_t motor_driver_set(const motor_command_t *command);
esp_err_t motor_driver_emergency_stop(void);
void motor_driver_clear_stop_latch(void);

#endif
