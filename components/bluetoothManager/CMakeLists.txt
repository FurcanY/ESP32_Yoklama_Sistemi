idf_component_register(
    SRCS "bluetooth_manager.c"
    INCLUDE_DIRS "."
    REQUIRES handleManager nvs_flash bt esp_system esp_timer
)
