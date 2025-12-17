#include "mqttManager.h"

#include "esp_err.h"
#include "esp_log.h"
#include "mqtt_client.h"
#include "cJSON.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>
#include "time.h"

// ayarların olduğu dosya
#include "config.h"

// event group handle
#include "handle_manager.h"

static const char *TAG = "MQTT_MANAGER";
static esp_mqtt_client_handle_t mqtt_client = NULL;

/* ===================== GLOBAL DEĞİŞKENLER ===================== */

volatile bool ota_trigger_flag = false;

/* Varsayılan config (NVS boşsa kullanılır) */
device_config_t g_config = {
    .device_id = "ESP-Furkan",
    .mqtt_timeout_ms = 5000,
    .retry_count = 5
};

/* ===================== NVS İŞLEMLERİ ===================== */

/* Config'i komple NVS'e yazar */
static void save_config_to_nvs(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS acilamadi (%s)", esp_err_to_name(err));
        return;
    }

    err = nvs_set_blob(h, "device_cfg", &g_config, sizeof(g_config));
    if (err == ESP_OK) {
        nvs_commit(h);
        ESP_LOGI(TAG, "Config NVS'e kaydedildi");
    } else {
        ESP_LOGE(TAG, "Config NVS'e yazilamadi (%s)", esp_err_to_name(err));
    }

    nvs_close(h);
}

/* Açılışta çağrılır – NVS varsa komple config yüklenir */
void init_config_from_nvs(void)
{
    nvs_handle_t h;
    size_t size = sizeof(g_config);

    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "NVS yok, varsayilan config kullaniliyor");
        return;
    }

    err = nvs_get_blob(h, "device_cfg", &g_config, &size);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Config NVS'ten yuklendi");
    } else {
        ESP_LOGW(TAG, "NVS bos, varsayilan config kullaniliyor");
    }

    nvs_close(h);
}

/* ===================== CONFIG GÜNCELLEME ===================== */
/*
    
    - Backend bir değer değiştiğinde SADECE o değeri göndermez
    - Config tablosundaki TÜM alanları gönderir

    Bu yüzden burada:
    - Gelen JSON -> komple yeni config kabul edilir
    - Lokal g_config tamamen overwrite edilir
    - Ardından NVS'e yazılır
*/
static void update_config_from_full_json(const char *json_string)
{
    cJSON *root = cJSON_Parse(json_string);
    if (!root) {
        ESP_LOGE(TAG, "Config JSON parse hatasi");
        return;
    }

    device_config_t new_cfg = g_config; // güvenli kopya (eksik alan olursa diye)

    cJSON *item;


    // yeni bir config alanı kaydedilirse burada yeni bir if state ile değer alınır.

    item = cJSON_GetObjectItem(root, "device_id");
    if (cJSON_IsString(item)) {
        strncpy(new_cfg.device_id, item->valuestring, sizeof(new_cfg.device_id) - 1);
        new_cfg.device_id[sizeof(new_cfg.device_id) - 1] = '\0';
    }

    item = cJSON_GetObjectItem(root, "mqtt_timeout_ms");
    if (cJSON_IsNumber(item)) {
        new_cfg.mqtt_timeout_ms = (uint16_t)item->valueint;
    }

    item = cJSON_GetObjectItem(root, "retry_count");
    if (cJSON_IsNumber(item)) {
        new_cfg.retry_count = (uint8_t)item->valueint;
    }

    /* Config değişti mi? */
    if (memcmp(&g_config, &new_cfg, sizeof(device_config_t)) != 0) {
        g_config = new_cfg;
        save_config_to_nvs();

        ESP_LOGI(TAG, "Config guncellendi");

    }

    cJSON_Delete(root);
}

/* ===================== MQTT EVENT HANDLER ===================== */

static void mqtt_event_handler(void *handler_args,
                               esp_event_base_t base,
                               int32_t event_id,
                               void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {

    case MQTT_EVENT_CONNECTED:
        ESP_LOGI(TAG, "MQTT baglandi");

        esp_mqtt_client_subscribe(mqtt_client, MQTT_TOPIC_OTA, 0);
        esp_mqtt_client_subscribe(mqtt_client, TOPIC_CONFIG_SET, 0);

        if (system_event_group) {
            xEventGroupSetBits(system_event_group, MQTT_CONNECTED_BIT);
            xEventGroupClearBits(system_event_group, MQTT_DISCONNECTED_BIT);

            xEventGroupClearBits(system_event_group, ALL_INITIALIZED_BIT);
            
        }

        // bağlandıktan sonra tüm sistem initialize olunca config tablosu iste
        xEventGroupWaitBits(
            system_event_group,
            ALL_INITIALIZED_BIT,
            pdFALSE,    // Bitleri clear etme
            pdFALSE,    // Tüm bitler değil
            pdMS_TO_TICKS(15000)  // 15 saniye MQTT timeout
        );

        /* config tablosu  istenir */
        mqtt_request_config();
        break;

    case MQTT_EVENT_DATA: {
        char *message = strndup(event->data, event->data_len);
        if (!message) break;

        if (strncmp(event->topic, MQTT_TOPIC_OTA, event->topic_len) == 0) {
            if (strstr(message, MQTT_RECEIVED_MSG)) {
                ota_trigger_flag = true;
            }
        }
        else if (strncmp(event->topic, TOPIC_CONFIG_SET, event->topic_len) == 0) {
            /* Backend buraya FULL CONFIG gönderir */
            update_config_from_full_json(message);
        }

        free(message);
        break;
    }

    case MQTT_EVENT_DISCONNECTED:
        ESP_LOGW(TAG, "MQTT baglantisi kesildi");

        if (system_event_group) {
            xEventGroupSetBits(system_event_group, MQTT_DISCONNECTED_BIT);
            xEventGroupClearBits(system_event_group, MQTT_CONNECTED_BIT);

            xEventGroupClearBits(system_event_group, ALL_INITIALIZED_BIT);
        }
        break;

    case MQTT_EVENT_ERROR:
        ESP_LOGE(TAG, "MQTT hata olustu");
        if (system_event_group) {
            xEventGroupSetBits(system_event_group, MQTT_DISCONNECTED_BIT);
            xEventGroupClearBits(system_event_group, MQTT_CONNECTED_BIT);

            xEventGroupClearBits(system_event_group, ALL_INITIALIZED_BIT);
        }
        break;

    default:
        break;
    }
}

/* ===================== NVS DATA KAYDETME ===================== */

/* Son sensor verisini NVS'e kaydeder */
static void save_last_sensor_data_to_nvs(bool led_state)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &h);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS acilamadi (%s)", esp_err_to_name(err));
        return;
    }

    // LED durumunu kaydet
    err = nvs_set_u8(h, "last_led_state", led_state ? 1 : 0);
    
    // Zaman damgasını kaydet
    time_t now = time(NULL);
    err = nvs_set_i64(h, "last_sensor_time", now);
    
    // Değişiklikleri kaydet
    nvs_commit(h);
    nvs_close(h);
    
    ESP_LOGD(TAG, "Son sensor verisi kaydedildi: LED=%d", led_state);
}

/* Son sensor verisini NVS'ten okur */
void get_last_sensor_data_from_nvs(void)
{
    nvs_handle_t h;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &h);
    if (err != ESP_OK) {
        ESP_LOGE (TAG,"HATA olustu %s", esp_err_to_name(err));
        return;
    }


    uint8_t led_state = 0;
    err = nvs_get_u8(h, "last_led_state", &led_state);
    if (err != ESP_OK) {
        ESP_LOGE (TAG,"HATA olustu %s", esp_err_to_name(err));
        return;
    }


    int64_t now = 0;
    err = nvs_get_i64(h, "last_sensor_time", &now);
    if (err != ESP_OK) {
        ESP_LOGE (TAG,"HATA olustu %s", esp_err_to_name(err));
        return;
    }

    ESP_LOGI (TAG,"Son sensor verisi : %d, time= %d",led_state,now);
    nvs_close(h);
}


/* ===================== MQTT VERİ GÖNDERME ===================== */
// şu anlık deneme amaçlı sadece led'in durumu gönderiliyor.

void mqtt_send_sensor_data(bool led_state)
{
    if (!mqtt_client) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "device_id", g_config.device_id);
    cJSON_AddBoolToObject(root, "led_state", led_state);

    char *json_payload = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(mqtt_client, TOPIC_DATA, json_payload, 0, 1, 0);

    // Son sensor verisini NVS'e kaydet
    save_last_sensor_data_to_nvs(led_state);

    ESP_LOGI(TAG, "Veri gonderildi: %s", json_payload);

    cJSON_Delete(root);
    free(json_payload);
}



/* ===================== CONFIG İSTEĞİ ===================== */
/*
    Backend:
    - Bu isteği alınca config tablosundaki TÜM alanları
      TOPIC_CONFIG_SET üzerinden geri yollar
*/
void mqtt_request_config(void)
{
    if (!mqtt_client) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "device_id", g_config.device_id);
    cJSON_AddStringToObject(root, "cmd", "get_config");

    char *json_payload = cJSON_PrintUnformatted(root);
    esp_mqtt_client_publish(mqtt_client, TOPIC_CONFIG_GET, json_payload, 0, 1, 0);

    ESP_LOGI(TAG, "Full config istegi gonderildi");

    cJSON_Delete(root);
    free(json_payload);
}

/* ===================== MQTT START ===================== */

void mqtt_app_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri  = MQTT_BROKER_URI,
        .broker.address.port = MQTT_PORT,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(
        mqtt_client,
        ESP_EVENT_ANY_ID,
        mqtt_event_handler,
        NULL
    );


    esp_mqtt_client_start(mqtt_client);
}
