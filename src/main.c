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

// OTA işlemleri için gerekli ayarlar 
#include "ota_manager.h"

// Wifi işlemleri için gerekli ayarlar
#include "wifi_manager.h"

extern EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0

// Veritabanı işlemleri için gerekli ayarlar
#include "db_manager.h"


void main_func(void);
void ota_initialize(void);
void nvs_initialize(void);
void check_mqtt_update(void);

static const char *TAG = "ESP_32_MAIN";


void app_main(void) {

    /*
        OTA, MQTT, NVS ve WIFI işlemleri başlatılır.
        LÜTFEN KODLARINIZI main_func FONKSİYONUNUN İÇİNE YAZINIZ.


        NOT:
            OTA initialize içerisinde wifi_init_sta çağrılıyor.
            Wifi manager içerisinde EventGroup aktif edilir
            Bu sayede wifi bağlantısı olmadan devam edilmez.
    */
    nvs_initialize(); //NVS başlatır.
    init_config_from_nvs(); // NVS'den config ayarlarını yükler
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
        // MQTT ile OTA güncelleme kontrolü (şu anlık polling)
        check_mqtt_update();

        // LED YAK
        ESP_LOGI(TAG, "LED 1");
        gpio_set_level(BLINK_GPIO, 1);
        mqtt_send_sensor_data(true); // "LED YANDI" bilgisini gönder
        // veritabanı gönderimi

        vTaskDelay(pdMS_TO_TICKS(config_poll_interval));

        // LED SONDUR
        ESP_LOGI(TAG, "LED 0");
        gpio_set_level(BLINK_GPIO, 0);
        mqtt_send_sensor_data(false); // "LED SONDU" bilgisini gönder

        // veritabanı gönderimi
        vTaskDelay(pdMS_TO_TICKS(config_poll_interval));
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

    // EventGroup'ta WIFI_CONNECTED_BIT (BIT0) set edilene kadar bekle
    // portMAX_DELAY: Sonsuza kadar bekle
    xEventGroupWaitBits(s_wifi_event_group,
                        WIFI_CONNECTED_BIT,
                        pdFALSE,
                        pdFALSE,
                        portMAX_DELAY);

    ESP_LOGI(TAG, "Wifi baglandi, islemlere devam ediliyor...");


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