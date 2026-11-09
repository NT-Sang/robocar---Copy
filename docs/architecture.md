# Architecture and hardware integration

## Confirmed implementation target

This checkout follows the hardware confirmed for the current prototype: classic ESP32 DevKit, ESP-IDF 5.4.4, HC-SR04, TB6612FNG, and no wheel encoder. It is not the ESP32-S3 baseline in `Specification_Robocar.md`; FR-04 (measured wheel speed and encoder plausibility) remains unimplemented.

## Runtime flow

```text
SensorTask --TRIG--> HC-SR04 --ECHO rising/falling ISR
                                     |
                       sample queue + direct task notification
                                     v
                               ObstacleTask
                          distance / timeout policy
                                     |
                    immediate, latched motor stop
                                     v
                   TB6612 STBY low + PWM duty zero

CommandTask -> NavigationTask -> latest-command mailbox -> MotorControlTask
SafetyTask -> heartbeat/state supervision -> motor stop override
TelemetryTask -> bounded telemetry queue -> LoggerTask -> serial CSV
```

The ISR records the ECHO event timestamp and pulse width, queues the sample without waiting, and notifies `ObstacleTask`. GPIO markers A, B, and C respectively mark ECHO completion, obstacle processing start, and the motor stop output update. Queue overflow is counted; three or more accumulated sample overflows force SAFE_STOP.

## Task model

| Task | Period / wait | Priority | Responsibility |
|---|---:|---:|---|
| SafetyTask | 5 ms | 8 | Heartbeats, state supervision, supervised reset |
| SensorTask | 60 ms | 6 | HC-SR04 trigger and 40 ms measurement timeout |
| MotorControlTask | 10 ms | 6 | Latest motor command, PWM update, deadline record |
| ObstacleTask | Event-driven; 120 ms notification timeout | 5 | Validate range, apply thresholds/hysteresis, stop decision, marker B |
| NavigationTask | Event wait up to 50 ms | 4 | Gate operator navigation commands by safety state |
| CommandTask | Serial line input | 3 | `start`, `stop`, `reset`, and direction commands |
| TelemetryTask | 100 ms | 2 | Periodic timing record |
| LoggerTask | Queue-driven | 1 | Non-blocking queue consumer and serial CSV output |

WCET and response-time values are not claimed here: the task model must be measured on the board, under the declared compiler and load, before any schedulability conclusion.

## Safety state

- Startup holds TB6612 STBY low. `INIT` only becomes `READY` after the application tasks are created and two consecutive valid readings exceed 350 mm.
- `start` moves `READY` to `RUNNING`; obstacle at or below 250 mm, three invalid readings, repeated queue overflow, missed hard job, or expired hard-task heartbeat causes latched `SAFE_STOP`.
- `reset` is only a request. SafetyTask clears the motor latch and returns to `READY` only when the sensor has recovered and monitored heartbeats are current.
- Peripheral/task initialization errors and motor output errors enter `FAULT`. Software stop is not a substitute for the physical motor power cutoff.
- A single front-facing ultrasonic sensor cannot determine a safe avoidance direction. The implementation therefore stops and waits for operator navigation input; it does not autonomously reverse or turn around an unseen obstacle.

## Pin map

| Signal | GPIO |
|---|---:|
| PWMA / PWMB | 25 / 26 |
| AIN1 / AIN2 | 27 / 14 |
| BIN1 / BIN2 | 32 / 33 |
| STBY | 13 |
| HC-SR04 TRIG / ECHO | 23 / 34 |
| Marker A / B / C | 18 / 19 / 21 |

Verify the pin map against the exact DevKit/module. ECHO must use an external divider or level shifter to keep the ESP32 input at or below 3.3 V. Use a pull-down on STBY, a physical motor-supply cutoff, suitable motor power, and a common ground. Do not test with the wheels on the floor until the direction and stop behavior have been checked with the wheels raised.

## Unverified assumptions

`d_stop=250 mm`, `d_resume=350 mm`, 400 permille maximum PWM, 60 ms measurement cycle, and 40 ms sensor timeout are initial settings, not measured safety limits. The HC-SR04 sensing cycle and stopping distance require bench and vehicle measurements. Because there is no encoder, speed calibration, three-speed stopping-distance evidence, and encoder plausibility checks cannot be completed on this hardware.
