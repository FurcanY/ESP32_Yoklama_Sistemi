#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include "stdbool.h"

void mqtt_app_start(void);
extern volatile bool ota_trigger_flag; // OTA işlemi tetikleme bayrağı dışarıdan erişilebilir olsun

#endif