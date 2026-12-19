idf_component_register(
    SRCS "main.c"
    INCLUDE_DIRS "."
    REQUIRES freertos esp_timer esp_adc driver monitoring wifi_manager notifications
)
