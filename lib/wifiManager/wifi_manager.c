#include "esp_log.h"
#include "esp_wifi.h"


#include "config.h" //ayarların olduğu dosya

static const char *TAG = "WIFI_MANAGER";



// -------------- EVENT GROUP TANIMLARI --------------
/* Wi-Fi bağlantı durumunu senkronize etmek için Event Group kullanıyoruz.
   Bu sayede main dosyasında "IP alana kadar bekle" diyebiliriz.
*/
EventGroupHandle_t s_wifi_event_group;
#define WIFI_CONNECTED_BIT BIT0


// -------------- WIFI ISLEMLERI --------------


/*
    Wifi Event Handler
    esp kartının bağlantı sürecindeki olayları yönetir. 
    !  Bu handler'ı biz yazıyoruz. Daha sonra event handler register fonskiyonuna bu handler'ı veriyoruz.  !

    ESP-IDF, herhangi bir Wi-Fi veya IP olayı olduğunda otomatik olarak bu fonksiyonu çağırır.
    esp_event_base_t : olayın hangi gruba ait olduğunu belirtir.

    event_handler_arg : olay işleyici argümanı, genellikle NULL olarak bırakılır.
    event_base : olayın ait olduğu temel (base) grubu.
    event_id : olayın kimliğini belirtir.
    event_data : olayla ilgili verileri içerir.

*/
static void wifi_event_handler(void *arg, esp_event_base_t event_base,int32_t event_id, void *event_data) {

    // wifi başlatıldığında bağlanma isteği gönderir ( handler ile bu durumu yakaladık)
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        esp_wifi_connect();
    } 

    // wifi bağlantısı kesildiğinde tekrar bağlanma isteği gönderir
    else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        esp_wifi_connect();
        // Bağlantı koptuğu için ilgili biti temizle (Bağlı değil)
        xEventGroupClearBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
        ESP_LOGI(TAG, "WiFi koptu, tekrar deneniyor...");
    } 

    // IP alındığında IP bilgilerini loglar
    else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        ESP_LOGI(TAG, "IP Alındı: " IPSTR, IP2STR(&event->ip_info.ip));
        // IP alındığına göre "Bağlandı" bitini set et
        xEventGroupSetBits(s_wifi_event_group, WIFI_CONNECTED_BIT);
    }
}



/*
    Wifi Inıt STA

    STA: Station Mode, yani ESP32'nin bir Wi-Fi ağına bağlanmasını, client olarak çalışmasını sağlar.

    eps_netif_init(): Ağ ( netif - network interface ) ve event sistemini başlatır.
    esp_event_loop_create_default(): Varsayılan olay döngüsünü oluşturur.
    esp_netif_create_default_wifi_sta(): Varsayılan Wi-Fi istasyon (STA) . LwIP için köprülemeleri oluşturur.

    WIFI_INIT_CONFIG_DEFAULT() makrosu ile varsayılan bir yapı oluşturulur (event queue, driver yapılandırmaları vs).
    esp_wifi_init(&cfg): Wi-Fi sürücüsünü başlatır.

    esp_event_handler_instance_register(): Olay işleyicisini (handler) Wi-Fi ve IP olayları için kaydeder.

    wifi_config_t yapısı ile Wi-Fi SSID ve şifre bilgileri ayarlanır.
    esp_wifi_set_mode(WIFI_MODE_STA): Wi-Fi modunu istasyon (STA) yapar
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config): Wi-Fi configi ayarlar.

    esp_wifi_start(): Wi-Fi sürücüsünü başlatır ve bağlantı sürecini başlatır.

*/

void wifi_init_sta(void) {
    
    // Event Group nesnesini oluştur
    s_wifi_event_group = xEventGroupCreate();


    esp_netif_init();
    esp_event_loop_create_default();
    esp_netif_create_default_wifi_sta();
    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    esp_wifi_init(&cfg);
    esp_event_handler_instance_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL, NULL);
    esp_event_handler_instance_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL, NULL);

    wifi_config_t wifi_config = {
         .sta = { .ssid = WIFI_SSID, .password = WIFI_PASS } 
    };

    esp_wifi_set_mode(WIFI_MODE_STA);
    esp_wifi_set_config(WIFI_IF_STA, &wifi_config);
    esp_wifi_start();
}