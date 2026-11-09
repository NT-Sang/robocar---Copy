#ifndef APP_TYPES_H
#define APP_TYPES_H

#include <stdint.h>

typedef enum
{
    SENSOR_VALID = 0,
    SENSOR_TIMEOUT,
    SENSOR_OUT_OF_RANGE,
    SENSOR_INVALID
} sensor_status_t;

typedef struct
{
    uint32_t seq;
    int64_t t_event_us;
    uint32_t distance_mm;
    uint32_t echo_pulse_us;
    sensor_status_t status;
} distance_sample_t;

typedef struct
{
    int16_t left_permille;
    int16_t right_permille;
} motor_command_t;

typedef struct
{
    uint32_t run_id;
    uint64_t timestamp_us;
    char task[16];
    char event[12];
    uint64_t release_us;
    uint64_t start_us;
    uint64_t finish_us;
    uint64_t deadline_us;
    uint8_t miss;
    uint32_t distance_mm;
    int16_t speed_permille;
    uint32_t sensor_queue_depth;
    uint32_t sensor_queue_drops;
    uint32_t telemetry_queue_drops;
} telemetry_record_t;

#endif
