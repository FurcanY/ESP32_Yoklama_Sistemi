idf_component_register(
    SRCS "mqttManager.c"
    INCLUDE_DIRS "."
    REQUIRES handleManager mqtt esp_event nvs_flash esp_wifi json
)
