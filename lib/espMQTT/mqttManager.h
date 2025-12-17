#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <stdbool.h>
#include <stdint.h>

#include "freertos/event_groups.h"

// Extern global değişkenler
extern volatile bool ota_trigger_flag;
extern uint16_t config_poll_interval;

// Fonksiyonlar
void mqtt_app_start(void);
void mqtt_send_sensor_data(bool led_state);
void mqtt_request_config(void);

// NVS İşlemleri
void init_config_from_nvs(void); // Açılışta çağrılacak

//event group handle 
extern EventGroupHandle_t s_mqtt_event_group;
extern const int MQTT_CONNECTED_BIT;
extern const int MQTT_DISCONNECTED_BIT;


#endif /* MQTT_MANAGER_H */