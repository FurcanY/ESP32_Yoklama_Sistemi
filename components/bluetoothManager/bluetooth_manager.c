#include "bluetooth_manager.h"
//event group handle
#include "handle_manager.h"
#include <stdio.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_log.h"
#include "nvs_flash.h"
#include "esp_bt_main.h"
#include "esp_bt_device.h"
#include "esp_gap_ble_api.h"
#include "esp_bt.h"




#define TAG "BT_MANAGER"

// --- UUID VE VERİ AYARLARI ---
// Flutter'ın tanıması için gerekli olan UUID (Little Endian)
static uint8_t service_uuid_128[] = {
    0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
    0x9e, 0x45, 0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f
};

// Yayınlanacak Veri Paketi
static uint8_t raw_adv_data[] = {
    // Flags: Genelde 0x06 (General Discoverable + BR/EDR Not Supported)
    0x02, 0x01, 0x06,
    
    // 128-bit Service UUID
    0x11, 0x07, 
    0x4b, 0x91, 0x31, 0xc3, 0xc9, 0xc5, 0xcc, 0x8f,
    0x9e, 0x45, 0xb5, 0x1f, 0x01, 0xc2, 0xaf, 0x4f,

    // Cihaz Adı (İsteğe bağlı)
    0x0A, 0x0B, 'E', 'S', 'P', '_', 'F', 'U', 'R', 'K', 'A', 'N'
};

// Yayın Parametreleri
static esp_ble_adv_params_t adv_params = {
    .adv_int_min        = 0x20, // Min aralık
    .adv_int_max        = 0x40, // Max aralık
    .adv_type           = ADV_TYPE_IND, // Bağlanabilir
    .own_addr_type      = BLE_ADDR_TYPE_PUBLIC, // Donanım MAC adresini kullan
    .channel_map        = ADV_CHNL_ALL,
    .adv_filter_policy  = ADV_FILTER_ALLOW_SCAN_ANY_CON_ANY,
};

// --- OLAY YÖNETİCİSİ (CALLBACK) ---

static void gap_event_handler(esp_gap_ble_cb_event_t event, esp_ble_gap_cb_param_t *param) {
    switch (event) {
        case ESP_GAP_BLE_ADV_DATA_RAW_SET_COMPLETE_EVT:
            ESP_LOGI(TAG, "Veri hazir, yayin baslatiliyor...");
            esp_ble_gap_start_advertising(&adv_params);
            break;
        
        case ESP_GAP_BLE_ADV_START_COMPLETE_EVT:
            if (param->adv_start_cmpl.status != ESP_BT_STATUS_SUCCESS) {
                ESP_LOGE(TAG, "Yayin hatasi: 0x%x", param->adv_start_cmpl.status);
            } else {

                ESP_LOGI(TAG, "YAYIN AKTIF (UUID: 4faf...)");

                // flag'leri hazirlama
                xEventGroupClearBits(system_event_group,BLE_DISCONNECTED_BIT);
                xEventGroupSetBits (system_event_group,BLE_CONNECTED_BIT);
            }
            break;
            
        case ESP_GAP_BLE_SEC_REQ_EVT:
            // Bağlantı isteği gelirse kabul et
            esp_ble_gap_security_rsp(param->ble_security.ble_req.bd_addr, true);
            break;

        default:
            break;
    }
}

// --- DIŞARIYA AÇILAN FONKSİYON ---
void bluetooth_manager_init(void) {
    esp_err_t ret;

    // 1. NVS Başlat (main içerisinde başlatılır.)


    // 2. Controller Başlat
    esp_bt_controller_config_t bt_cfg = BT_CONTROLLER_INIT_CONFIG_DEFAULT();
    ret = esp_bt_controller_init(&bt_cfg);
    if (ret) {
        ESP_LOGE(TAG, "Controller baslatmada hata!");
        return;
    }

    ret = esp_bt_controller_enable(ESP_BT_MODE_BLE);
    if (ret) {
        ESP_LOGE(TAG, "Controller aktiflestirmede hata");
        return;
    }

    // 3. Bluedroid Stack Başlat
    ret = esp_bluedroid_init();
    if (ret) {
        ESP_LOGE(TAG, "Bluedroid baslatmada hata");
        return;
    }

    ret = esp_bluedroid_enable();
    if (ret) {
        ESP_LOGE(TAG, "Bluedroid aktiflestirmede hata");
        return;
    }

    // 4. Callback Kaydı ve Veri Yükleme
    ESP_LOGI(TAG, "Bluetooth Manager baslatiliyor...");
    
    ret = esp_ble_gap_register_callback(gap_event_handler);
    if (ret) {
        ESP_LOGE(TAG, "Gap kaydinda hata");
        return;
    }

    // Bu fonksiyon çağrıldığında işlem biterse, yukarıdaki CALLBACK tetiklenir ve yayın başlar.
    ret = esp_ble_gap_config_adv_data_raw(raw_adv_data, sizeof(raw_adv_data));
    if (ret) {
        ESP_LOGE(TAG, "config adv veri hatasi !");
        return;
    }




}