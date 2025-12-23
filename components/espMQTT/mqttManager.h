#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "handle_manager.h"

// NVS ile kaydedilecek verilerin daha kontrol edilebilir olması için struct kullanılır.
typedef struct {
    char mac_address [18];
    char device_id[32];
    uint16_t mqtt_timeout_ms;
    uint8_t retry_count;

} device_config_t;

// değişken bildirme
extern volatile bool ota_trigger_flag;
extern device_config_t g_config;


// Fonksiyonlar
void mqtt_app_start(void);
void mqtt_send_sensor_data(bool led_state);
void get_last_sensor_data_from_nvs(void);
void save_last_sensor_data_to_nvs(bool led_state);
void mqtt_request_config(void);

// NVS İşlemleri
void init_config_from_nvs(void); // Açılışta çağrılacak



#endif /* MQTT_MANAGER_H */