
# ESP32 ile Veritabanına Veri Loglama

Esp32 kartında projenize göre tutmanız gereken bir sürü değişken olabilir ve bunları gözlemlemek istediğinizde aşağıdaki yolları kullanmanız gereklidir.

1) ### **Yerel Depolama (Flash):** Preferences kütüphanesi (NVS - Non-Volatile Storage).
    
    ESP32 için özel olarak geliştirilmiş **Preferences** kütüphanesi kullanılmalıdır. Verileri adres hesabı yapmadan key-value olarak flash bellekte NVS bölümünde saklar.

        nvs_handle_t my_handle;
        esp_err_t err;

        err = nvs_open(NVS_NAMESPACE,NVS_READWRITE,&my_handle); //nvs sistemini açma

        if ( err == ESP_OK) {
            
            // cache ve sonra flash ile güncelle
            nvs_set_str(my_handle, key, value);
            nvs_commit(my_handle);
        }

        nvs_close(my_handle);
        
    Bu kullanım tipi en son tutulan veri için kullanımı uygundur. Veritabanında sorun çıkarsa veya bağlantı koparsa, esp32 kartından bu verinin son halini alarak veri kaybını önleriz.
    
---


2) ### **Uzaktan Loglama (Database):** HTTP POST (REST API) veya MQTT protokolü.

    ESP32 kartının log tutmak için direkt veritabanına bağlanması kartı çok yorar ve direkt güvenlik açığı ortaya çıkarabilir.

    Bunun yerine bir Backend-as-a-Service modeli kullanacağız.

    ESP32 kartı standalone (tek başına) internete çıkıp veriti bir yere bırakması gereklidir.

    **Supabase** bu işi bizim için çözecektir. Tablo oluşturduktan sonra bize o tabloya veri yazmak için bir web linki (REST API) verir. Eğer böyle olmasaydı araya bir REST API yazmamız gerekli olacaktı, bu da sadece esp32 kartının kullanıldığı bir proje için çok mümkün bir senaryo değildir.


## Supabase kullanımı:

Supabase'e github ile kayıt olduktan sonra free versyion ile arayüze erişim yapalım.

- Yeni bir proje oluşturup gerekli bilgileri giriyoruz.
- Daha sonra soldaki panelden yeni bir tablo oluşturalım.
- Ben denemelik şu anda esp32 kartımın GPIO 2 pinine bağlı olan LED bilgisini veritabanına kaydedeceğim.

Tablonun bilgileri aşağıdaki gibidir:

||||
|---|---|---|
|Name|led_test_log|veritabanı ismi|
|id|int8|default id|
|created_at|timestamp|default tarih|
|esp_device|text|esp32 kartının ismi|
|value|bool|LED'in durumu|

Daha sonra settings içerisinde Data API seçeneğinden `Project URL` kopyalayalım. URL sonuna tablo ile ilgili kısımları eklememzi gerekli. Çünkü gönderilen verinin nereye tam olarak ulaşması gerektiğini söylemeliyiz.

Benim tabloma göre URL sonuna `/rest/v1/led_test_log` eklenmesi gereklidir.

API Keys kısmından da `Legacy anoni service_role API keys` kısmına girelim. `anon_public` verisini kopyalayıp kaydedelim. Bu anahtar ile REST API kullanabileceğiz.

Son olarak veritabanındaki tablonun RLS ayarının değiştirilmesi gereklidir. Bu RLS korumalı mod anlamına gelir. RLS kapatmak bir çözümdür.

Diğer bir çözüm ise `Authentication -> Policies` kısmından yeni bir politika ekleyip `INSERT` işlemine anon rolü için izin verilmelidir. Ben şu anlık RLS kapatıp devam ediyorum.

## Veri kaydetme kütüphanesi oluşturma

Bunları yaptıktan sonra artık projemizde veritabanı işlemlerini kullanabiliriz.
Veritabanı işlemleri ve NVS Flash işlemlerini kullanmak için bir adet kütüphane oluşturmak istiyorum. Bütün fonksiyonlar orada bulunsun, `main.c` içerisinde kalabalık oluştursun istemiyorum.

> Oluşturacağımız aslında bir kütüphane sayılmaz, kodu daha iyi kontrol etmek için ayrı bir yere fonksiyonlarımızı ve değişkenlerimizi yazıyoruz.

lib klasörü içerisine ``espDatabase`` adınd bir klasör oluşturup içerisine de ``db_manager.h`` ve ``db_manager.c`` dosyalarını oluşturuyorum.


