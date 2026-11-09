#ifndef APP_CONFIG_H
#define APP_CONFIG_H

#include "driver/gpio.h"

#define ROBOCAR_SAFETY_PERIOD_MS          5
#define ROBOCAR_SENSOR_PERIOD_MS         60
#define ROBOCAR_SENSOR_TIMEOUT_MS        40
#define ROBOCAR_MOTOR_PERIOD_MS          10
#define ROBOCAR_TELEMETRY_PERIOD_MS     100
#define ROBOCAR_SENSOR_TIMEOUT_COUNT      3

#define ROBOCAR_OBSTACLE_STOP_MM        250U
#define ROBOCAR_OBSTACLE_RESUME_MM      350U
#define ROBOCAR_SENSOR_MIN_MM            20U
#define ROBOCAR_SENSOR_MAX_MM          4000U
#define ROBOCAR_MOTOR_MAX_PERMILLE      400

/* ESP32 DevKit GPIO assignment; verify the exact board/module before wiring. */
#define GPIO_MOTOR_LEFT_PWM             GPIO_NUM_25
#define GPIO_MOTOR_RIGHT_PWM            GPIO_NUM_26
#define GPIO_MOTOR_LEFT_IN1             GPIO_NUM_27
#define GPIO_MOTOR_LEFT_IN2             GPIO_NUM_14
#define GPIO_MOTOR_RIGHT_IN1            GPIO_NUM_32
#define GPIO_MOTOR_RIGHT_IN2            GPIO_NUM_33
#define GPIO_MOTOR_STBY                 GPIO_NUM_13
#define GPIO_SENSOR_TRIGGER             GPIO_NUM_23
#define GPIO_SENSOR_ECHO                GPIO_NUM_34
#define GPIO_MARK_A                     GPIO_NUM_18
#define GPIO_MARK_B                     GPIO_NUM_19
#define GPIO_MARK_C                     GPIO_NUM_21

#define TELEMETRY_QUEUE_LENGTH          32
#define SENSOR_QUEUE_LENGTH              4
#define MOTOR_COMMAND_QUEUE_LENGTH       1
#define TASK_STACK_SIZE_DEFAULT       4096

#endif
