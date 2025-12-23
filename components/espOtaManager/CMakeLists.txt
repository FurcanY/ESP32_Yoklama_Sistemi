idf_component_register(
    SRCS "ota_manager.c"
    INCLUDE_DIRS "."
    REQUIRES handleManager app_update esp_http_client esp_https_ota nvs_flash esp_wifi esp_system json mbedtls
)
