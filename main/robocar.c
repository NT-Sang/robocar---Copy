/*
 * SPDX-FileCopyrightText: 2010-2022 Espressif Systems (Shanghai) CO LTD
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <inttypes.h>
#include "sdkconfig.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_chip_info.h"
#include "esp_flash.h"
#include "esp_system.h"
#include <stdint.h>
#include <stdbool.h>
#include "esp_log.h"
#include "esp_timer.h"

/* ================= CONFIGURATION ================= */
#define SAFETY_TASK_PERIOD_MS      5
#define SAFETY_TASK_PRIORITY       8
#define SAFETY_TASK_STACK_SIZE     4096
#define SAFETY_TASK_PERIOD_US      \
    (SAFETY_TASK_PERIOD_MS * 1000ULL)

    #define LOG_INTERVAL_CYCLES        200

static const char *TAG = "SAFETY";
/* ================= SYSTEM STATE ================= */
typedef enum
{
    SYSTEM_INIT = 0,
    SYSTEM_READY,
    SYSTEM_RUNNING,
    SYSTEM_SAFE_STOP,
    SYSTEM_FAULT
} system_state_t;
/*
 * Phiên bản đầu tiên chỉ kiểm tra task và timing.
 * Các trạng thái sẽ được tích hợp với Safety Manager
 * khi triển khai đầy đủ hệ thống.
 */
static system_state_t g_system_state = SYSTEM_INIT;

/* ================= TIMING STATISTICS ================= */
typedef struct
{
    uint32_t cycle_count;
    uint32_t deadline_misses;

    uint64_t last_execution_us;
    uint64_t max_execution_us;
} safety_stats_t;

static safety_stats_t g_safety_stats = {0};

/* ================= SAFETY TASK ================= */

static void SafetyTask(void *pvParameters)
{
    (void)pvParameters;

    TickType_t last_wake_time = xTaskGetTickCount();

    const TickType_t period_ticks =
        pdMS_TO_TICKS(SAFETY_TASK_PERIOD_MS);

    if (period_ticks == 0)
    {
        ESP_LOGE(TAG, "Invalid task period");
        vTaskDelete(NULL);
    }

    ESP_LOGI(TAG, "SafetyTask started");
    ESP_LOGI(TAG, "Period: %d ms", SAFETY_TASK_PERIOD_MS);
    ESP_LOGI(TAG, "Priority: %d", SAFETY_TASK_PRIORITY);

    while (1)
    {
        /*
         * 1. Bắt đầu đo thời gian thực thi.
         */
        const int64_t start_us = esp_timer_get_time();
int a = 0;
        /*
         * 2. Kiểm tra trạng thái hệ thống.
         *
         * Đây mới là bộ khung.
         * Sau này sẽ bổ sung:
         * - Kiểm tra heartbeat của các task.
         * - Kiểm tra dữ liệu cảm biến có quá hạn không.
         * - Kiểm tra lỗi encoder và motor.
         * - Yêu cầu SAFE_STOP khi phát hiện lỗi.
         */
        switch (g_system_state)
        {
            case SYSTEM_INIT:
                /*
                 * Chưa cho phép xe chạy.
                 * Sẽ bổ sung điều kiện khởi tạo hoàn tất.
                 */
                break;

            case SYSTEM_READY:
                /*
                 * Hệ thống đã sẵn sàng nhưng chưa chạy.
                 */
                break;

            case SYSTEM_RUNNING:
                /*
                 * Giám sát các điều kiện an toàn.
                 */
                break;

            case SYSTEM_SAFE_STOP:
                /*
                 * Sau này sẽ tích hợp với cơ chế dừng động cơ.
                 */
                break;

            case SYSTEM_FAULT:
            default:
                /*
                 * Phát hiện trạng thái không hợp lệ.
                 * Phiên bản hiện tại chưa có motor driver.
                 */
                break;
        }

        /*
         * 3. Kết thúc đo thời gian thực thi.
         */
        const int64_t finish_us = esp_timer_get_time();

        const uint64_t execution_us =
            (uint64_t)(finish_us - start_us);

        g_safety_stats.cycle_count++;
        g_safety_stats.last_execution_us = execution_us;

        if (execution_us > g_safety_stats.max_execution_us)
        {
            g_safety_stats.max_execution_us = execution_us;
        }

        /*
         * 4. Kiểm tra thời gian thực thi có vượt chu kỳ không.
         *
         * Đây chỉ là kiểm tra sơ bộ:
         * execution time > 5 ms.
         *
         * Nó chưa thay thế được phép kiểm tra đầy đủ
         * deadline, jitter và response time.
         */
        if (execution_us > SAFETY_TASK_PERIOD_US)
        {
            g_safety_stats.deadline_misses++;
        }

        /*
         * 5. Ngủ đến thời điểm đánh thức theo chu kỳ.
         *
         * Khác với vTaskDelay(5), vTaskDelayUntil()
         * giúp duy trì lịch phát hành task ổn định hơn.
         */
        vTaskDelayUntil(
            &last_wake_time,
            period_ticks
        );

        /*
         * 6. In thống kê định kỳ để kiểm tra hoạt động.
         *
         * Chỉ dùng log để thử nghiệm ban đầu.
         * Không dùng số đo này làm kết quả timing chính thức,
         * vì logging có thể làm ảnh hưởng lịch chạy.
         */
        if ((g_safety_stats.cycle_count %
             LOG_INTERVAL_CYCLES) == 0)
        {
            ESP_LOGI(
                TAG,
                "Cycles=%lu, last_exec=%llu us, "
                "max_exec=%llu us, deadline_misses=%lu",
                (unsigned long)g_safety_stats.cycle_count,
                (unsigned long long)
                    g_safety_stats.last_execution_us,
                (unsigned long long)
                    g_safety_stats.max_execution_us,
                (unsigned long)
                    g_safety_stats.deadline_misses
            );
        }
    }
}

/* ================= APPLICATION ENTRY ================= */

void app_main(void)
{
    ESP_LOGI(TAG, "Robocar SafetyTask test");

    BaseType_t result = xTaskCreate(
        SafetyTask,
        "SafetyTask",
        SAFETY_TASK_STACK_SIZE,
        NULL,
        SAFETY_TASK_PRIORITY,
        NULL
    );

    if (result != pdPASS)
    {
        ESP_LOGE(TAG, "Failed to create SafetyTask");
        return;
    }

    ESP_LOGI(TAG, "SafetyTask created successfully");
}
