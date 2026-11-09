# Firmware build baseline

| Item | Current checkout |
|---|---|
| ESP-IDF | v5.4.4 |
| Target | `esp32` |
| Configured board | ESP32 DevKit; exact module/revision still to be recorded |
| CPU / FreeRTOS | 240 MHz, one core, 1 kHz tick |
| Flash configuration | 2 MB, from the current `sdkconfig` |
| Compiler | Xtensa ESP32 GCC 14.2.0 |
| Optimization | `-Og` |
| Radio | Not initialized by this firmware |

`sdkconfig.defaults` records the intended target, tick rate, core count, and CPU frequency. ESP-IDF applies defaults when creating a configuration; it does not overwrite existing `sdkconfig` values automatically. Check the effective configuration after changing IDF versions or targets.

The firmware was built with ESP-IDF v5.4.4 for `esp32`. A clean build does **not** constitute hardware baseline acceptance. The following evidence remains outstanding:

- Record the exact DevKit/module and verify the pin map, motor driver, sensor level shifter, and physical motor cutoff.
- Flash and run on the board; verify task startup, sensor timeout, SAFE_STOP, reset, and direction control with wheels raised.
- Capture at least 1,000 usable CSV timing records and A/B/C logic-analyzer traces.
- Repeat the build from a clean clone and retain the effective `sdkconfig`, toolchain version, and build flags.
- Add encoder hardware and retarget to ESP32-S3 if the course's original baseline and FR-04 are mandatory.

Do not treat the proposed 250 mm stop threshold, 350 mm recovery threshold, 40% PWM limit, or the document's timing targets as validated measurements.
