idf_component_register(
    SRCS "db_manager.c"
    INCLUDE_DIRS "."
    REQUIRES nvs_flash esp_http_client json esp_wifi esp-tls mbedtls
)
