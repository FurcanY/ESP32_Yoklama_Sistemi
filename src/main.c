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

// Bluetooth işlemleri için gerekli ayarlar
#include "bluetooth_manager.h"

// Event Group Handle için gerekli ayarlar
#include "handle_manager.h"

// Main func ayarları
static const char *TAG = "ESP_32_MAIN";

void main_func(void);
void check_mqtt_update(void);
void system_initialize(void);



void app_main(void) {

    /*
        NVS, WIFI, BLUETOOTH, OTA ve MQTT sistemleri baslatilir.
        LÜTFEN KODLARINIZI main_func FONKSİYONUNUN İÇİNE YAZINIZ.

    */
    system_initialize();

    main_func();      // Kullanıcı kodları bu fonksiyonun içine yazılacak
}


//-------- MAIN FUNC Ayarları --------

#include "driver/gpio.h"
#define BLINK_GPIO 2
#define BUTTON_GPIO 4


#define LED_BIT     0   // states değişkeninin 0. biti LED durumu için
#define BUTTON_BIT  1   // states değişkeninin 1. biti BUTON durumu için
#define LAST_BUTTON_BIT 2  // Önceki buton durumu için


static uint8_t states = 0x00;

#define SET_BIT(var, bit)   ((var) |= (1 << (bit)))
#define CLEAR_BIT(var, bit) ((var) &= ~(1 << (bit)))
#define TOGGLE_BIT(var, bit) ((var) ^= (1 << (bit)))
#define GET_BIT(var, bit)   (((var) >> (bit)) & 0x01)

//---- KULLANICI KODLARI BU FONKSİYONUN İÇİNE YAZILACAK ----
void main_func(void) {


    gpio_reset_pin(BLINK_GPIO);
    gpio_set_direction(BLINK_GPIO, GPIO_MODE_OUTPUT);

    gpio_set_direction(BUTTON_GPIO, GPIO_MODE_INPUT);
    gpio_set_pull_mode(BUTTON_GPIO, GPIO_PULLUP_ONLY); // Dahili pull-up

    // başlangıçta LED kapalı
    gpio_set_level(BLINK_GPIO, 0);
    CLEAR_BIT(states, BLINK_GPIO);

    while(1) {
        // MQTT ile OTA güncelleme kontrolü (şu anlık polling)
        check_mqtt_update();
        EventBits_t status = xEventGroupGetBits(system_event_group);

        // Buton durumunu oku (Pull-up olduğu için basılıyken 0)
        uint8_t current_button_state = gpio_get_level(BUTTON_GPIO);
        
        // Önceki buton durumunu al
        uint8_t last_button_state = GET_BIT(states, LAST_BUTTON_BIT);
        
        // Buton durumunu güncelle
        if (current_button_state == 0) { // Buton BASILI
            SET_BIT(states, BUTTON_BIT);
        } else { // Buton BIRAKILMIŞ
            CLEAR_BIT(states, BUTTON_BIT);
        }
        
        // BUTON BASMA ANI TESPİTİ (Falling Edge: 1 -> 0)
        // Eğer önceki durum HIGH (1) ve şimdi LOW (0) ise butona basılmış demektir
        if (last_button_state == 1 && current_button_state == 0) {
            // LED durumunu DEĞİŞTİR (toggle)
            TOGGLE_BIT(states, LED_BIT);
            
            // LED'i güncelle
            gpio_set_level(BLINK_GPIO, GET_BIT(states, LED_BIT));

            //wifi bağlıysa MQTT gönder
            if ( (status& WIFI_CONNECTED_BIT) && (status & MQTT_CONNECTED_BIT)) {

                mqtt_send_sensor_data(GET_BIT(states, LED_BIT));

            }

            // Son sensor verisini NVS'e kaydet
            save_last_sensor_data_to_nvs(GET_BIT(states, LED_BIT));

        }
        
        // Önceki buton durumunu kaydet
        if (current_button_state == 0) {
            SET_BIT(states, LAST_BUTTON_BIT);
        } else {
            CLEAR_BIT(states, LAST_BUTTON_BIT);
        }
        
        // Küçük bekleme (debounce için)
        vTaskDelay(70 / portTICK_PERIOD_MS);
    

    }


}


void check_mqtt_update(void) {


    if (ota_trigger_flag) {
        ESP_LOGI(TAG, "MQTT ile OTA güncelleme kontrolü tetiklendi.");
        ota_update_check();
        ota_trigger_flag = false; // Bayrağı sıfırla
    }
}

void system_initialize(void){

    // EVENT GROUP INITIALIZE

    ESP_LOGI (TAG,"event group system baslatiliyor...");
    system_event_init();


    // NVS INITIALIZE
    
    ESP_LOGI (TAG,"NVS system baslatiliyor...");
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase()); 
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);

    // nvs'de tutulan değerler de başlatılır
    init_config_from_nvs();

    xEventGroupSetBits(system_event_group,NVS_READY_BIT);


    // WIFI INITIALIZE
    ESP_LOGI (TAG,"WIFI baslatiliyor...");
    wifi_init_sta();

    // EventGroup'ta WIFI_CONNECTED_BIT (BIT0) set edilene kadar bekle
    // portMAX_DELAY: Sonsuza kadar bekle
    EventBits_t bits = xEventGroupWaitBits(system_event_group,
                        WIFI_CONNECTED_BIT,
                        pdFALSE,
                        pdFALSE,
                        portMAX_DELAY);
    
    if (bits & WIFI_CONNECTED_BIT) {
        ESP_LOGI(TAG,"Wifi baglantisi gerceklesti");
    }
    else {
        ESP_LOGE(TAG,"Wifi baglantisi zaman asimi. Sistem tekrar baslatiliyor.");
        esp_restart();
    }

    //BLUETOOTH INITIALIZE
    ESP_LOGI(TAG,"Bluetooth baslatiliyor...");
    bluetooth_manager_init();

    // EventGroup'ta BLE_CONNECTED_BIT ( set edilene kadar bekle
    // portMAX_DELAY: Sonsuza kadar bekle
    bits = xEventGroupWaitBits(system_event_group,
                        BLE_CONNECTED_BIT,
                        pdFALSE,
                        pdFALSE,
                        portMAX_DELAY);
    
    if (bits & BLE_CONNECTED_BIT) {
        ESP_LOGI(TAG,"Bluetooth baglantisi gerceklesti");
    }
    else {
        ESP_LOGE(TAG,"Bluetooth baglantisi zaman asimi. Sistem tekrar baslatiliyor.");
        esp_restart();
    }

    // OTA INITIALIZE

    ESP_LOGI (TAG,"OTA baslatiliyor...");
    const esp_partition_t *running = esp_ota_get_running_partition();
    esp_ota_img_states_t ota_state;

    if (esp_ota_get_state_partition(running, &ota_state) == ESP_OK) {
        if (ota_state == ESP_OTA_IMG_PENDING_VERIFY) {
            ESP_LOGI(TAG, "Sistem kararlı, güncelleme onaylandı.");
            // düzgün çalışmasını onayla
            esp_ota_mark_app_valid_cancel_rollback();
        }
    }
    // ilk başlangıçta OTA Update  check yapılır.
    /*  Test için kapalı
        ota_update_check();
    */
    

    xEventGroupWaitBits(system_event_group,
                        OTA_READY_BIT,
                        pdFALSE,
                        pdFALSE,
                        portMAX_DELAY);                    

    //MQTT INITIALIZE
    
    ESP_LOGI (TAG,"MQTT baslatiliyor...");
    mqtt_app_start();
    
    bits = xEventGroupWaitBits(
        system_event_group,
        MQTT_CONNECTED_BIT,
        pdFALSE,    // Bitleri clear etme
        pdFALSE,    // Tüm bitler değil
        pdMS_TO_TICKS(15000)  // 15 saniye MQTT timeout
    );
    
    if (bits & MQTT_CONNECTED_BIT) {
        ESP_LOGI(TAG, "MQTT baglantisi gerceklesti");
    } else {
        ESP_LOGW(TAG, "MQTT baglantisi zaman asimi. Sistem tekrar baslatiliyor.");

        esp_restart();
    }

    ESP_LOGI(TAG, "Gerekli baglantilar gerceklestirildi.");
    ESP_LOGI(TAG, "Main function'a geciliyor...");

    // sistem initialize edildi.
    xEventGroupSetBits(system_event_group,ALL_INITIALIZED_BIT);

}