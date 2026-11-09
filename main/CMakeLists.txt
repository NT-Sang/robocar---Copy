idf_component_register(SRCS
                    "robocar.c"
                    "safety_manager.c"
                    "motor_driver.c"
                    "distance_sensor.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_timer esp_rom esp_driver_gpio esp_driver_ledc)
