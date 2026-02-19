#include "mqttManager.h"
#include "esp_err.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "esp_crt_bundle.h"
#include <cJSON.h>
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>
#include "time.h"

#include "config.h"
#include "handle_manager.h"
#include "esp_mac.h"

static const char *TAG = "MQTT_MANAGER";
static esp_mqtt_client_handle_t mqtt_client = NULL;

volatile bool ota_trigger_flag = false;

/* Varsayılan config */
device_config_t g_config = {
    .mac_address = "00:00:00:00:00:00",
    .device_id = "ESP-Furkan",
    .mqtt_timeout_ms = 5000,
    .retry_count = 5
};


/* ===================== SENSÖR VERİSİ HAFIZA İŞLEMLERİ ===================== */

/**
 * @brief Son LED durumunu ve zaman damgasını NVS'e kaydeder.
 * Bu fonksiyon, MQTT ile veri her başarılı gönderildiğinde çağrılabilir.
 */
void save_last_sensor_data_to_nvs(bool led_state)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS Yazma Hatasi (%s)", esp_err_to_name(err));
        return;
    }

    // LED durumunu 0 veya 1 olarak kaydet
    nvs_set_u8(h, "last_led_state", led_state ? 1 : 0);
    
    // İşletim sisteminden o anki zamanı al ve kaydet
    time_t now = time(NULL);
    nvs_set_i64(h, "last_sensor_time", (int64_t)now);
    
    nvs_commit(h);
    nvs_close(h);
    
    ESP_LOGD(TAG, "Hafizaya kaydedildi: LED=%d, Zaman=%ld", led_state, (long)now);
}

/**
 * @brief Cihaz açıldığında hafızadaki en son durumu okur.
 * Genellikle app_main veya init aşamasında bir kez çağrılır.
 */
void get_last_sensor_data_from_nvs(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Hafizada kayitli sensor verisi bulunamadi (Yeni cihaz?)");
        return;
    }

    uint8_t led_state = 0;
    int64_t last_time = 0;

    // Verileri oku
    esp_err_t err_led = nvs_get_u8(h, "last_led_state", &led_state);
    esp_err_t err_time = nvs_get_i64(h, "last_sensor_time", &last_time);

    if (err_led == ESP_OK && err_time == ESP_OK) {
        ESP_LOGI(TAG, "Hafizadan geri yuklendi -> Durum: %s, Son Islem: %lld", 
                 led_state ? "ACIK" : "KAPALI", last_time);
    }

    nvs_close(h);
}

/* ===================== MAC VE NVS İŞLEMLERİ ===================== */

static void fetch_and_set_mac_address(void)
{
    uint8_t mac[6];
    // esp_read_mac fonksiyonu esp_mac.h ile gelir
    esp_err_t err = esp_read_mac(mac, ESP_MAC_WIFI_STA);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "MAC adresi okunamadi: %s", esp_err_to_name(err));
        return;
    }
    
    // Backend'in beklediği format: AA:BB:CC:DD:EE:FF
    snprintf(g_config.mac_address, sizeof(g_config.mac_address), 
             "%02X:%02X:%02X:%02X:%02X:%02X",
             mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);

    ESP_LOGI(TAG, "Cihaz MAC Adresi: %s", g_config.mac_address);
}

static void save_config_to_nvs(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h) != ESP_OK) return;

    nvs_set_blob(h, "device_cfg", &g_config, sizeof(g_config));
    nvs_commit(h);
    nvs_close(h);
    ESP_LOGI(TAG, "Config NVS'e kalici olarak kaydedildi");
}

void init_config_from_nvs(void)
{
    nvs_handle_t h;
    size_t size = sizeof(g_config);
    if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &h) == ESP_OK) {
        if (nvs_get_blob(h, "device_cfg", &g_config, &size) == ESP_OK) {
            ESP_LOGI(TAG, "Config NVS'ten yüklendi");
        }
        nvs_close(h);
    }
    // MAC adresi her zaman donanımdan güncel alınmalı
    fetch_and_set_mac_address();
}

/* ===================== CONFIG GÜNCELLEME ===================== */

static void update_config_from_full_json(const char *json_string)
{
    cJSON *root = cJSON_Parse(json_string);
    if (!root) return;

    // Sadece değişebilen alanları güncelle (MAC adresi değişmez)
    cJSON *item;
    bool changed = false;

    item = cJSON_GetObjectItem(root, "mqtt_timeout_ms");
    if (cJSON_IsNumber(item) && g_config.mqtt_timeout_ms != item->valueint) {
        g_config.mqtt_timeout_ms = (uint16_t)item->valueint;
        changed = true;
    }

    item = cJSON_GetObjectItem(root, "retry_count");
    if (cJSON_IsNumber(item) && g_config.retry_count != item->valueint) {
        g_config.retry_count = (uint8_t)item->valueint;
        changed = true;
    }

    if (changed) {
        save_config_to_nvs();
        ESP_LOGI(TAG, "Yeni ayarlar uygulandi ve NVS'e yazildi");
    }

    cJSON_Delete(root);
}

/* ===================== MQTT EVENT HANDLER ===================== */

static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT Baglandi");
        esp_mqtt_client_subscribe(mqtt_client, MQTT_TOPIC_OTA, 0);
        esp_mqtt_client_subscribe(mqtt_client, TOPIC_CONFIG_SET, 0);

        if (system_event_group) {
            xEventGroupSetBits(system_event_group, MQTT_CONNECTED_BIT);
            xEventGroupClearBits(system_event_group, MQTT_DISCONNECTED_BIT);
        }

        // Bağlantı kurulur kurulmaz config isteği at
        mqtt_request_config();
        break;

    case MQTT_EVENT_DATA: {
        char *message = strndup(event->data, event->data_len);
        if (!message) break;

        if (strncmp(event->topic, MQTT_TOPIC_OTA, event->topic_len) == 0) {
            if (strstr(message, MQTT_RECEIVED_MSG)) ota_trigger_flag = true;
        } 
        else if (strncmp(event->topic, TOPIC_CONFIG_SET, event->topic_len) == 0) {
            update_config_from_full_json(message);
        }
        free(message);
        break;
    }

    case MQTT_EVENT_DISCONNECTED:
        if (system_event_group) {
            xEventGroupSetBits(system_event_group, MQTT_DISCONNECTED_BIT);
            xEventGroupClearBits(system_event_group, MQTT_CONNECTED_BIT);
        }
        break;

    default: break;
    }
}

/* ===================== MQTT VERİ GÖNDERME ===================== */

void mqtt_send_sensor_data(bool led_state)
{
    if (!mqtt_client) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "mac", g_config.mac_address); 
    cJSON_AddBoolToObject(root, "led_state", led_state);

    char *json_payload = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(mqtt_client, TOPIC_DATA, json_payload, 0, 1, 0);

    cJSON_Delete(root);
    free(json_payload);
    ESP_LOGI(TAG,"led verisi gonderildi !");
}

void mqtt_request_config(void)
{
    if (!mqtt_client) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "mac", g_config.mac_address);
    cJSON_AddStringToObject(root, "cmd", "get_config");

    char *json_payload = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(mqtt_client, TOPIC_CONFIG_GET, json_payload, 0, 1, 0);

    ESP_LOGI(TAG, "Config istegi (MAC tabanli) gonderildi");

    cJSON_Delete(root);
    free(json_payload);
}

void mqtt_app_start(void)
{
    ESP_LOGI(TAG, "MQTT baslatiliyor... %s", MQTT_BROKER_URI);
    
    // .crt_bundle_attach = esp_crt_bundle_attach
    // bu kod ile manuel sertifika yazmaya gerek kalmadan mqtt broker'a bağlanmayı başardık.
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker = {
            .address.uri = MQTT_BROKER_URI,
            .verification = {
                .crt_bundle_attach = esp_crt_bundle_attach,
                .skip_cert_common_name_check = false,
            },
            
        },
        .credentials = {
            .client_id = MQTT_CLIENT_ID,
            .username = MQTT_USERNAME,
            .authentication.password = MQTT_PASSWORD
        },
        .network = {
            .timeout_ms = 10000,
            .disable_auto_reconnect = false,
        },
        .session = {
            .keepalive = 60,
        },
    };
    
    //config verilerine göre mqtt istemci (client) initialize et
    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);

    // olay isleyici : her olay olduğunda hangi fonskiyon çağırılacak onu söyler.
    esp_mqtt_client_register_event
                                (mqtt_client,        // hangi client için
                                ESP_EVENT_ANY_ID,    // hangi eventler için 
                                mqtt_event_handler,  // hangi fonksiyon kullanılacak
                                NULL);               // ekstra parametre yok
    // mqtt istemciyi baslat.
    esp_mqtt_client_start(mqtt_client);
}