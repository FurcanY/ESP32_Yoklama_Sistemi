#include "ota_manager.h"
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_system.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_ota_ops.h"
#include "esp_http_client.h"
#include "esp_https_ota.h"
#include "nvs_flash.h"
#include "cJSON.h"
#include "esp_crt_bundle.h"

// Proje ayarlarını içe config.h ile aktarırız. 
//Gerekli olan urller, token'lar vs. burada tanımlanır.
#include "config.h" 


// event group handle
#include "handle_manager.h"

static const char *TAG = "OTA_MANAGER";
char new_version_tag[32] = {0};     // yeni firmware versiyonunu saklar
char download_url[256] = {0};       // firmware indirme url'sini saklar



// ============================================================
//  OTA YÖNETİMİ   - OVER THE AIR 
//  burada ota işlemleri yapıılır.
//  ESP32'nin github üzerinden yeni firmware indirip kendini güncellemesini sağlar.
// 
//
// Eğer OTA dışında kod yüklemek isterseniz, main.c dosyasındaki app_main fonksiyonunda gerekli işlemleri yapabilirsiniz.
// ============================================================








// ------------ HTTP ISLEMLERI ------------

/*

    --- HTTP EVENT HANDLERLERI ---

    GitHub API'sine bağlanırken ve OTA dosyasını indirirken kullanılacak event handler fonksiyonları.
    Bu fonksiyonlar, HTTP olaylarını yönetir ve gerekli başlıkları ayarlar.

    _http_event_handler_json: GitHub API'sine bağlanırken kullanılan event handler.
    _http_event_handler_ota: OTA dosyasını indirirken kullanılan event handler.
    check_github_update: GitHub'da yeni bir sürüm olup olmadığını kontrol eder.
    run_ota_with_progress: OTA işlemini başlatır ve ilerleme durumunu loglar.

*/



/*
    --- JSON Event Handler ---

    Bu ayarlamalar ile beraber GitHub API'sinden JSON formatında veri alabiliriz. Handler içinde gerekli header'lar ayarlanır.


    esp_http_client_event_t *evt — HTTP istemci olay bilgilerini taşıyan struct. İçinde olay türü (evt->event_id), istemci handle (evt->client), gelen veri pointer’ı vb. bulunur.

    HTTP_EVENT_ON_CONNECTED — Bağlantı kurulduğunda tetiklenen olay türü. ( handshake varsa ve bağlandıysa )
*/

esp_err_t _http_event_handler_json(esp_http_client_event_t *evt) {
    if (evt->event_id == HTTP_EVENT_ON_CONNECTED) {

        char auth_header[128]; 

        //github token ile yetkilendirme başlığı oluşturma yapılır.
        snprintf(auth_header, sizeof(auth_header), "token %s", GITHUB_TOKEN);

        // HTTP istemci ile sunucu arasında bağlantıda tanıma işlemleri header ile yapılır.
        // perform fonksiyonu çağrıldığında bu header'lar istekle birlikte gönderilir.
        esp_http_client_set_header(evt->client, "Authorization", auth_header);
        // GitHub API'sinden JSON formatında veri almak için Accept header'ı ayarlanır.
        // yani API JSON formatında cevap versin diye.
        esp_http_client_set_header(evt->client, "Accept", "application/vnd.github.v3+json");

    }
    return ESP_OK;
}

/*
    --- OTA Dosya Event Handler ---

    Bu ayarlamalar ile beraber GitHub'dan OTA dosyasını indirebiliriz. Handler içinde gerekli header'lar ayarlanır.

    esp_http_client_event_t *evt — HTTP istemci olay bilgilerini taşıyan struct. İçinde olay türü (evt->event_id), istemci handle (evt->client), gelen veri pointer’ı vb. bulunur.

    HTTP_EVENT_ON_CONNECTED — Bağlantı kurulduğunda tetiklenen olay türü. ( handshake varsa ve bağlandıysa )

    HTTP_EVENT_REDIRECT — Sunucu tarafından yönlendirme yapıldığında tetiklenen olay türü.
*/
esp_err_t _http_event_handler_ota(esp_http_client_event_t *evt) {

    if (evt->event_id == HTTP_EVENT_ON_CONNECTED) {
        char auth_header[128];
        snprintf(auth_header, sizeof(auth_header), "token %s", GITHUB_TOKEN);
        esp_http_client_set_header(evt->client, "Authorization", auth_header);
        // GitHub'dan ikili dosya (binary) formatında veri almak için Accept header'ı ayarlanır.
        esp_http_client_set_header(evt->client, "Accept", "application/octet-stream");

        //
    } 

    else if (evt->event_id == HTTP_EVENT_REDIRECT) {
        // Yönlendirme durumunda Authorization header'ını kaldırırız.
        esp_http_client_set_header(evt->client, "Authorization", NULL);
    }


    return ESP_OK;
}




/*
    --- GITHUB VERSİYON KONTROLÜ ---

    GitHub'da yeni bir sürüm olup olmadığını kontrol eder.
    Eğer yeni sürüm varsa, indirme URL'sini ve versiyon etiketini saklar.

    esp_err_t check_github_update() — GitHub'da yeni bir sürüm olup olmadığını kontrol eden fonksiyon.
    ESP_OK — Yeni sürüm bulunduğunda döner.
    ESP_FAIL — Yeni sürüm bulunamadığında veya hata oluştuğunda döner.

    esp_http_client_config_t:   
        http client için yapılandırma oluşturur
        event_handler: HTTP olaylarını yönetmek için kullanılan event handler fonksiyonunu belirtir. Bunu biz yazdık.

    esp_http_client_handle_t:
    esp_http_client_init: HTTP istemcisini başlatır ve yapılandırmayı uygular.

    esp_http_client_open: HTTP istemcisini açar ve bağlantı kurar.

    esp_http_client_cleanup: HTTP istemcisini kapatır ve temizler.

    cJSON_GetObjectItemCaseSensitive: JSON nesnesinden belirli bir anahtarın değerini alır. Bu, JSON verisini ayrıştırmak için kullanılır.

*/
esp_err_t check_github_update() {
    ESP_LOGI(TAG, "GitHub versiyon kontrolü yapiliyor.");

    esp_http_client_config_t config = {
        .url = GITHUB_REPO_URL, .method = HTTP_METHOD_GET, .crt_bundle_attach = esp_crt_bundle_attach,
        .disable_auto_redirect = true, .timeout_ms = 10000, .event_handler = _http_event_handler_json,
    };

    esp_http_client_handle_t client = esp_http_client_init(&config);
    esp_err_t err = esp_http_client_open(client, 0);

    // Eğer bağlantı açılamazsa hata döner
    if (err != ESP_OK) { esp_http_client_cleanup(client); return err; }
    
    int content_length = esp_http_client_fetch_headers(client);
    // Eğer başlıklar alınamazsa hata döner
    if (content_length < 0) { esp_http_client_cleanup(client); return ESP_FAIL; }
    
    // JSON verisini saklamak için bellek ayırır
    // content_length kadar yer ayırır ve sonuna NULL karakter ekler.
    char *buffer = malloc(content_length + 1);

    // Eğer bellek ayırılamazsa hata döner
    if (buffer == NULL) { esp_http_client_cleanup(client); return ESP_FAIL; }
    int read_len = esp_http_client_read_response(client, buffer, content_length);
    // Okunan verinin sonuna NULL karakter ekler
    // Bu, C dilinde string olarak kullanılabilmesi için gereklidir.
    buffer[read_len] = 0;

    // HTTP istemcisini kapatır ve temizler
    esp_http_client_cleanup(client);

    // JSON verisini bufferdan alır ve ayrıştırır.
    cJSON *json = cJSON_Parse(buffer);
    if (json == NULL) { free(buffer); return ESP_FAIL; }

    cJSON *tag = cJSON_GetObjectItemCaseSensitive(json, "tag_name");
    if (cJSON_IsString(tag) && (tag->valuestring != NULL)) strncpy(new_version_tag, tag->valuestring, 32);

    cJSON *assets = cJSON_GetObjectItemCaseSensitive(json, "assets");
    cJSON *asset = NULL; 
    bool found = false;

    // assets dizisi içinde döngü yapar ve her bir asset'i kontrol eder.
    cJSON_ArrayForEach(asset, assets) {
        cJSON *name = cJSON_GetObjectItemCaseSensitive(asset, "name");
        // Eğer asset'in adı BINARY_FILENAME ile eşleşiyorsa, indirme URL'sini alır
        // ve found bayrağını true yapar.
        if (cJSON_IsString(name) && strcmp(name->valuestring, BINARY_FILENAME) == 0) {
            // direct download URL'sini alır
            cJSON *url = cJSON_GetObjectItemCaseSensitive(asset, "url");
            if (cJSON_IsString(url)) 
            { 
                // İndirme URL'sini yerel değişkene saklar.
                strncpy(download_url, url->valuestring, 256); found = true; break; 
            }
        }
    }
    // gerekli bilgi alındıktan sonra JSON nesnesini siler ve belleği temizler.
    cJSON_Delete(json); free(buffer);
    return found ? ESP_OK : ESP_FAIL;
}


/*
    --- OTA İNDİRME VE YÜKLEME ---

    GitHub'dan OTA dosyasını indirir ve yükler.
    İlerleme durumunu loglar ve işlem tamamlandığında cihazı yeniden başlatır.

    OTA için indirme URL bulunduktan sonra bu fonksiyon çağrılır.
    Tekrardan HTTP istemcisi oluşturulur ve OTA işlemi başlatılır.

    crt_bundle_attach: SSL sertifika doğrulaması için gerekli sertifika demetini ekler.
    event_handler: yazmış olduğumuz OTA event handler fonksiyonunu belirtir.
    keep_alive_enable: bağlantının açık kalmasını sağlar.
    buffer_size: indirme için kullanılacak tampon boyutunu belirtir.


*/
void run_ota_with_progress() {


    
    ESP_LOGI(TAG, "Güncelleme Başlatılıyor. URL: %s", download_url);

    esp_http_client_config_t config = {
        .url = download_url, .crt_bundle_attach = esp_crt_bundle_attach,
        .event_handler = _http_event_handler_ota, .timeout_ms = 60000, 
        .keep_alive_enable = true, .buffer_size = 4096, .buffer_size_tx = 4096,
    };

    // sadece http_config alanını doldur, geri kalan structaki alanlar default kalacak
    esp_https_ota_config_t ota_config = { .http_config = &config };

    // OTA işlemi için handle oluşturulur ( ota_handle bir pointer'dır. biz ona NULL değer verdik. )
    esp_https_ota_handle_t ota_handle = NULL;
    

    // OTA işlemi başlatılır ( ota_handle gerçek değerini burada alır. )
    // bir ota başlat ve handle'ı benim verdiğim pointer'ıma yaz.
    esp_err_t err = esp_https_ota_begin(&ota_config, &ota_handle);

    if (err != ESP_OK) 
    { 
        ESP_LOGE(TAG, "OTA Başlatılamadı"); 
        
        return; 
    }

    // Dosya boyutunu alırız
    int total_len = esp_https_ota_get_image_size(ota_handle);
    int last_percent = 0;

    while (1) {

        // ota işlemini gerçekleştirir
        // firmware indiriliyor ve flasha yazılıyor
        err = esp_https_ota_perform(ota_handle);
        // hata varsa dur.
        if (err != ESP_ERR_HTTPS_OTA_IN_PROGRESS)
            break;

        // Yüzde Hesaplama
        // şu zamana kadar kaç byte indirildiğini alır
        int cur_len = esp_https_ota_get_image_len_read(ota_handle);
        if (total_len > 0) {
            int percent = (cur_len * 100) / total_len;
            if (percent >= last_percent + 10) { // Her %10'da bir yaz
                ESP_LOGI(TAG, "İndiriliyor... %% %d", percent);
                last_percent = percent;
            }
        }
    }

    if (err != ESP_OK) {
        ESP_LOGE(TAG, "OTA Hatası: %s", esp_err_to_name(err));
        esp_https_ota_abort(ota_handle);
    } 
    else {
        // OTA işlemi başarıyla tamamlandıysa bitir
        err = esp_https_ota_finish(ota_handle);

        if (err == ESP_OK) {
            ESP_LOGW(TAG, "OTA BAŞARILI! 3 Saniye içinde OTOMATİK restart atılacak.");
            vTaskDelay(3000 / portTICK_PERIOD_MS);
            esp_restart();
        } 
        else {
            ESP_LOGE(TAG, "OTA Bitirme Hatası");
        }
    }
}

void ota_update_check(void) {

    ESP_LOGI(TAG, "OTA Güncelleme Kontrolü Başlatılıyor...");

    ESP_LOGI(TAG, "Mevcut Versiyon: %s", SOFTWARE_VERSION);

    if (check_github_update() == ESP_OK) {
        if (strcmp(new_version_tag, SOFTWARE_VERSION) != 0) {
            ESP_LOGW(TAG, "YENİ GÜNCELLEME VAR: %s. Güncelleme başlatılıyor", new_version_tag);
            // alınan yeni sürümün OTA işlemi başlatılır.

            //  OTA event handle group 
            // OTA_READY_BIT ilk başta 1 olur, güncelleme başladığında 0 olur
            // güncelleme yaparken main.c içerisinde başka işlem yapılmaz.

            if (system_event_group) {
                xEventGroupClearBits(system_event_group,OTA_READY_BIT);
            }
            run_ota_with_progress();
        } 
        else {
            ESP_LOGI(TAG, "Sistem güncel.");
            // sistem kontrol yaptıktan sonra OTA_READY_BIT 1 yapılır.
            if (system_event_group) {
                xEventGroupSetBits(system_event_group,OTA_READY_BIT);
            }
        }
    }

}