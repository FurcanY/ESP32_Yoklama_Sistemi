#ifndef HANDLE_MANAGER_H
#define HANDLE_MANAGER_H

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "esp_log.h"



/**
 *      HANDLE MANAGER
 *      Author: Furkan YILDIRIM
 *  
 *      event group handle işlemleri bu dosya içinde yapılacaktır.
 *      main.c içerisinde birden fazla sistem initialize edilir.
 *      bu initialize edilen sistemlerin kontrolü FreeRTOS event handle group ile yapılır
 *      böylece bir sistem arıza yaptığında esp32 bunu kontrol ederek error olduğunu bildirir.
 * 
 *      Initialize edilen sistemler:
 *      - NVS
 *      - WIFI
 *      - BLUETOOTH
 *      - OTA       : initialize edilirken update check yapılır.
 *      - MQTT
 */


/* Flag bit tanımlamaları */

#define NVS_READY_BIT           (1 << 0)
#define WIFI_CONNECTED_BIT      (1 << 1)
#define WIFI_DISCONNECTED_BIT   (1 << 2)
#define BLE_CONNECTED_BIT       (1 << 3)
#define BLE_DISCONNECTED_BIT    (1 << 4)
#define OTA_READY_BIT           (1 << 5)
#define MQTT_CONNECTED_BIT      (1 << 6)     
#define MQTT_DISCONNECTED_BIT   (1 << 7)
#define ALL_INITIALIZED_BIT     (1 << 8)    


/* TUM SISTEM ICIN EVENT GROUP */

extern EventGroupHandle_t system_event_group;

/* Fonksiyonlar */


/**
 *  @brief 
 *      tüm sistemi kontrol eden event group handle başlatır.
 * 
 * 
 */
void system_event_init(void);



#endif // HANDLE_MANAGER_H