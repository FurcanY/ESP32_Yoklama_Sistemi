#include "handle_manager.h"
#include "esp_log.h"

static const char *TAG = "SYSTEM_EVENTS";

EventGroupHandle_t system_event_group;


void system_event_init(void){

    if (system_event_group == NULL){
        system_event_group = xEventGroupCreate();

        if(system_event_group){
            ESP_LOGI(TAG,"system event group olusturuldu");
            
            // flaglerin ilk hallerini ayarlama
            xEventGroupClearBits(system_event_group,NVS_READY_BIT);

            xEventGroupClearBits(system_event_group,WIFI_CONNECTED_BIT);
            xEventGroupSetBits (system_event_group,WIFI_DISCONNECTED_BIT);

            xEventGroupClearBits(system_event_group,BLE_CONNECTED_BIT);
            xEventGroupSetBits (system_event_group,BLE_DISCONNECTED_BIT);

            // şu anda versiyon kontrol test için kapalı
            ESP_LOGI(TAG,"test icin su anda OTA KONTROL KAPALIDIR!");
            xEventGroupSetBits (system_event_group,OTA_READY_BIT);

            xEventGroupClearBits(system_event_group,MQTT_CONNECTED_BIT);
            xEventGroupSetBits (system_event_group,MQTT_DISCONNECTED_BIT);

            xEventGroupClearBits(system_event_group,ALL_INITIALIZED_BIT);

        }
        else 
            ESP_LOGE(TAG,"system event group olusturulamadi");
    }
        
}