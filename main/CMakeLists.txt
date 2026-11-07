idf_component_register(SRCS "robocar.c"
                    PRIV_REQUIRES spi_flash
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_timer)
