#include "mqttManager.h"
#include "esp_log.h"
#include "config.h" // gerekli olan bilgiler buradan aktarılır
#include "mqtt_client.h"

static const char *TAG = "MQTT_MANAGER"; // Log etiket adı

/*
    MQTT İLE OTA GÜNCELLEME İÇİN GEREKLİ FONKSİYONLAR
    1. MQTT BAĞLANTI VE ABONE OLUMLARI
    2. MQTT MESAJ GELDİĞİNDE OTA İŞLEMİNİ TETİKLEME

    Tetiklenme sonucu ota_trigger_flag true olur ve main.c içerisindeki check_mqtt_update fonksiyonu ile
    ota_update_check fonksiyonu çağrrılır. Bu işlem şuan pooling ile yapılmaktadır.

    Daha sonra isterseniz:
    - MQTT mesajı geldiğinde direk olarak ota işlemini başlatabilirsiniz.
    - FreeRTOS task ile bu işlemi yapabilirsiniz.


*/
volatile bool ota_trigger_flag = false;  // OTA işlemi tetikleme bayrağı


/*
    --- MQTT EVENT HANDLER ---

    MQTT olaylarını yönetir.
    Bağlantı kurulduğunda belirtilen konuya abone olur.
    MQTT başlattığımızda bu fonksiyon tetiklenmiş olur. 



*/
static void mqtt_event_handler(void *handler_args, esp_event_base_t base, int32_t event_id, void *event_data)
{
    esp_mqtt_event_handle_t event = event_data;
    esp_mqtt_client_handle_t client = event->client;

    switch ((esp_mqtt_event_id_t)event_id) {

        case MQTT_EVENT_CONNECTED:
            ESP_LOGI(TAG, "MQTT Bağlandı, Abone olunuyor...");
            // Bağlantı kurulduğunda OTA konusuna abone olun
            esp_mqtt_client_subscribe(client, MQTT_TOPIC_OTA, 0);
            break;

        case MQTT_EVENT_DATA:
            ESP_LOGI(TAG, "MQTT Mesaj Geldi Topic: %.*s", event->topic_len, event->topic);
            
            // Gelen mesaj OTA ile ilgili mi kontrol et
            if (strncmp(event->topic, MQTT_TOPIC_OTA, event->topic_len) == 0) {

                //MQTT gelen mesajı kopyala
                char *message = strndup(event->data, event->data_len);
                
                if ( message != NULL ) {

                    if ( strcmp(message, MQTT_RECEIVED_MSG) == 0 ) {
                        ESP_LOGI(TAG, "OTA Mesajı Alındı: %s",message);
                        // OTA işlemini tetikle
                        ota_trigger_flag = true;
                    } 
                    else {
                        ESP_LOGI(TAG, "Bilinmeyen Mesaj: %s", message);
                    }
                

                    free(message);
                } 
                else 
                {
                    ESP_LOGE(TAG, "Mesaj kopyalanamadı!");
                }
            }
            break;
            
        default:
            break;
    }
}

/*
    --- MQTT BAĞLANTI FONKSİYONU ---

    MQTT bağlantısını başlatır ve event handler'ı kaydeder.
    Bu fonskiyon içerisinde config yapısı gerçek MQTT broker bilgileri ile doldurulur.


*/

void mqtt_app_start(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .broker.address.port = MQTT_PORT,

        //.credentials.username = MQTT_USERNAME,
        //.credentials.authentication.password = MQTT_PASSWORD,
    };

    // MQTT istemcisini başlat
    esp_mqtt_client_handle_t client = esp_mqtt_client_init(&mqtt_cfg);
    esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);

    // Başlat
    esp_mqtt_client_start(client);
}