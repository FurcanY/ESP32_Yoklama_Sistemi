#include "mqttManager.h"
#include "esp_err.h"
#include "esp_log.h"
#include "config.h" 
#include "mqtt_client.h"
#include "cJSON.h"
#include "nvs_flash.h"
#include "nvs.h"


// event group handle 
#include "handle_manager.h"

static const char *TAG = "MQTT_MANAGER";
static esp_mqtt_client_handle_t mqtt_client = NULL;

volatile bool ota_trigger_flag = false;
uint16_t config_poll_interval = 5000; // Varsayılan değer





/* NVS'e Veri Yaz (Backend'den yeni ayar gelince çalışır) */
void save_config_to_nvs(const char* key, uint16_t value) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &my_handle);

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS Acilamadi (%s)", esp_err_to_name(err));
        return;
    }

    err = nvs_set_u16(my_handle, key, value);
    if (err == ESP_OK) {
        err = nvs_commit(my_handle);
        ESP_LOGI(TAG, "NVS Guncellendi: %s -> %d", key, value);
    }
    nvs_close(my_handle);
}

/* NVS'den Veri Oku (Cihaz ilk açıldığında çalışır) */
void init_config_from_nvs(void) {
    nvs_handle_t my_handle;
    esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &my_handle);
    if (err == ESP_OK) {
        uint16_t val = 0;
        // poll_rate değerini çekmeye çalış
        if (nvs_get_u16(my_handle, "poll_rate", &val) == ESP_OK) {
            config_poll_interval = val;
            ESP_LOGI(TAG, "NVS'den yuklendi Poll Interval: %d", config_poll_interval);
        } else {
            ESP_LOGW(TAG, "NVS'de kayit yok, varsayilan kullaniliyor: %d", config_poll_interval);
        }
        nvs_close(my_handle);
    } else {
        ESP_LOGW(TAG, "NVS bos veya acilamadi, varsayilanlar geçerli.");
    }
}

/* JSON Parse ve NVS Kayıt */
void update_local_variables_from_json(const char *json_string) {
    cJSON *root = cJSON_Parse(json_string);
    if (root == NULL) {
        ESP_LOGE(TAG, "JSON Parse Hatasi");
        return;
    }

    cJSON *poll_item = cJSON_GetObjectItem(root, "poll_rate");
    if (cJSON_IsNumber(poll_item)) {
        uint16_t new_val = (uint16_t)poll_item->valueint;
        
        // Sadece değer değiştiyse işlem yap (Flash ömrünü koru)
        if (config_poll_interval != new_val) {
            config_poll_interval = new_val;
            save_config_to_nvs("poll_rate", config_poll_interval); // Kalıcı hafızaya yaz
            ESP_LOGI(TAG, "Backend'den guncellendi: %d", config_poll_interval);
        }
    }
    cJSON_Delete(root);
}

/* MQTT Event Handler */
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    
    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT Baglandi.");
            esp_mqtt_client_subscribe(mqtt_client, MQTT_TOPIC_OTA, 0);
            esp_mqtt_client_subscribe(mqtt_client, TOPIC_CONFIG_SET, 0);
            
            // Bağlandığı zaman bitler set clear edilmeli
            if (system_event_group){
                xEventGroupSetBits(system_event_group, MQTT_CONNECTED_BIT);
                xEventGroupClearBits(system_event_group, MQTT_DISCONNECTED_BIT);
            }

            // Bağlanır bağlanmaz güncel ayarları istenir
            mqtt_request_config(); 

            break;

        case MQTT_EVENT_DATA:

             char *message = strndup(event->data, event->data_len);
            if (message) {
                if (strncmp(event->topic, MQTT_TOPIC_OTA, event->topic_len) == 0) {
                     if (strstr(message, MQTT_RECEIVED_MSG) != NULL) ota_trigger_flag = true;
                } 
                else if (strncmp(event->topic, TOPIC_CONFIG_SET, event->topic_len) == 0) {
                    update_local_variables_from_json(message);
                }
                free(message);
            }
            break;
        
        case MQTT_EVENT_DISCONNECTED:
            ESP_LOGI(TAG, "MQTT bağlantısı kesildi");
            // Bağlantı kesildiğinde bitler set clear edilmeli.
            
            if (system_event_group) {
                xEventGroupSetBits(system_event_group, MQTT_DISCONNECTED_BIT);
                xEventGroupClearBits(system_event_group, MQTT_CONNECTED_BIT);
            }
            break;

        default: break;
    }
}

/*
    --- VERİ GÖNDERME FONKSİYONU ---
    Sensör verilerini JSON formatına çevirip sunucuya gönderir.
    Backend bunu alıp işleyecek ve cevap dönecektir.
*/
void mqtt_send_sensor_data(bool led_state)
{
    if (mqtt_client == NULL) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddBoolToObject(root, "led_state", led_state);
    
    char *json_payload = cJSON_PrintUnformatted(root);

    // Veri kanalına gönder
    esp_mqtt_client_publish(mqtt_client, TOPIC_TELEMETRY, json_payload, 0, 1, 0);
    
    ESP_LOGI(TAG, "Veri gonderildi: %s", json_payload);

    cJSON_Delete(root);
    free(json_payload);
}


/*
    --- KONFİGÜRASYON İSTEĞİ FONKSİYONU ---
    Sunucudan güncel konfigürasyon verilerini talep eder.

*/
void mqtt_request_config(void)
{
    if (mqtt_client == NULL) return;

    cJSON *root = cJSON_CreateObject();
    cJSON_AddStringToObject(root, "cmd", "get_config");

    char *json_payload = cJSON_PrintUnformatted(root);

    // İstek kanalına gönder
    esp_mqtt_client_publish(mqtt_client, TOPIC_CONFIG_GET, json_payload, 0, 1, 0);
    
    ESP_LOGI(TAG, "Config istegi atildi.");

    cJSON_Delete(root);
    free(json_payload);
}



void mqtt_app_start(void)
{

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .broker.address.port = MQTT_PORT,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    esp_mqtt_client_start(mqtt_client);
}