#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "esp_wifi.h"
#include "nvs_flash.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"


// ============================================================
//               AYARLAR
// ============================================================

// MQTT için gereli ayarlar
#include "mqtt_client.h"
#include "mqttManager.h"
void check_mqtt_update(void);

// OTA işlemleri için gerekli ayarlar 
#include "ota_manager.h"

// Wifi işlemleri için gerekli ayarlar
#include "wifi_manager.h"

// Veritabanı işlemleri için gerekli ayarlar
#include "db_manager.h"


void main_func(void);
void ota_initialize(void);
void nvs_initialize(void);

static const char *TAG = "ESP_32_MAIN";


void app_main(void) {

    /*
        OTA İŞLEMLERİ
        1. Sistem Başlatma (NVS ve Wifi)
        2. Doğrulama (Güncelleme sonrası crash olmadıysa onaylar)
        3. Güncelleme Kontrolü (MQTT ile tetiklenecek)


        DATABASE İŞLEMLERİ
        1. db_initialize ile NVS başlatılır.


        LÜTFEN KODLARINIZI main_func FONKSİYONUNUN İÇİNE YAZINIZ.
    
    */
    nvs_initialize(); //NVS başlatır.
    ota_initialize(); // OTA işlemleri başlatılır
    mqtt_app_start(); // MQTT başlatılır
    main_func();      // Kullanıcı kodları bu fonksiyonun içine yazılacak
}

#include "driver/gpio.h"
#define BLINK_GPIO 2

void main_func(void) {
    // KULLANICI KODLARI BU FONKSİYONUN İÇİNE YAZILACAK

    gpio_reset_pin(BLINK_GPIO);
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);

    while(1) {
        // MQTT ile OTA güncelleme kontrolü (şu anlık pooling)
        check_mqtt_update();

        // LED YAK
        ESP_LOGI(TAG, "LED 1");
        gpio_set_level(BLINK_GPIO, 1);

        // veritabanı gönderimi
        update_variable_bool("LED",true);
        vTaskDelay(10000 / portTICK_PERIOD_MS);

        // LED SONDUR
        ESP_LOGI(TAG, "LED 0");
        gpio_set_level(BLINK_GPIO, 0);

        // veritabanı gönderimi
        update_variable_bool("LED",false);
        vTaskDelay(10000 / portTICK_PERIOD_MS);
    }


}
void nvs_initialize(void){

    // 1. Sistem Başlatma (NVS ve Wifi)
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase()); 
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

}

void ota_initialize(void) {

    // Station olarak wifi başlat   
    wifi_init_sta();

    vTaskDelay(3000 / portTICK_PERIOD_MS);

    // 2. Doğrulama (Güncelleme sonrası crash olmadıysa onaylar)
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;
    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
        if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(TAG, "Sistem kararlı, güncelleme onaylandı.");
            // düzgün çalışmasını onayla
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }

    vTaskDelay(3000 / portTICK_PERIOD_MS);
    // 3. Güncelleme Kontrolu:
    // Güncelleme kontrolü artık MQTT mesajı ile tetiklenecektir.
    // ota_trigger_flag = true olursa güncelleme mesajı gelmiş ve güncelleme kontrolü yapılabilir anlamındadır.


}

void check_mqtt_update(void) {


    if (ota_trigger_flag) {
        ESP_LOGI(TAG, "MQTT ile OTA güncelleme kontrolü tetiklendi.");
        ota_update_check();
        ota_trigger_flag = false; // Bayrağı sıfırla
    }
}