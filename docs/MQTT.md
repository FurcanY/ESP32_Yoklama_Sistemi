# MQTT

MQTT (Message Queuing Telemetry Transport):

- Hafif, çok az bant genişliği tüketen bir publish/subscribe mesajlaşma protokolüdür.
- IoT cihazlarında (ESP32 gibi) cihazlarla sunucu arasında mesaj iletişimi için kullanılır.
- Cihaz bir broker üzerinden mesaj gönderir ve alır (ör: Mosquitto, HiveMQ, EMQX).


ESP32'de kullanmak için 3 temel şeyin bilinmesi gerekir

1) Broker 
- mesajların merkezde tutulduğu yerdir
- kendi mosquitto sunucun olabilir veya cloudmqtt gibi yerler olabilir.

2) Publisher
- Mesajı gönderen cihazdır
- esp32, telefon, bilgisayar olabilir

3) Subscriber
- mesajı dinleyen cihazır
- esp32 cihazı olabilir

---

## PROJEDE KULLANIMI

Bizim OTA işlemi şu and ESP32 kartının üzerinde bulunan EN butonuna basıldığı zaman versiyon kontrol yaparak güncelleme alıyor

Biz bunu değiştireceğiz. Sadece mqtt handler mesaj bekleyecek. Mesaj gelirse, kendisi OTA versiyon kontrol yapacak. Eğer yeni versiyon varsa güncelleme yapıp kendini resetleyecek.


---

### Dökümantasyon

Gerekli olan kütüphane : ``#include "mqtt_client.h"``

ESP32 MQTT 3 temel fonksiyonel yapı ile kullanılır:

#### MQTT Client Config: Ayarlar
#### MQTT EVENT Handler: Olay yakalayan fonksiyon
#### MQTT Start/Stop: Bağlantı başlatma

ek olarak:
- Publish fonksiyonu
- Subscribe işlemleri
- Event içinde gelen mesaj işleme


### MQTT Client Config

MQTT'ye bağlanmadan önce ayarlar yapılır.

    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = "broker sunucu adresi",
        .credentials.username = "kullanici",
        .credentials.client_id = "istemci id",
        .credentials.authentication.password = "sifre",
    };


### MQTT Event Handler

MQTT ile ilgili her olay buraya düşer

Bağlantı → Mesaj geldi → Kopma → Error → Subscribe onayı

[ESP32 MQTT Example Bakınız !](https://github.com/espressif/esp-idf/blob/v5.5.1/examples/protocols/mqtt/tcp/main/app_main.c)

Benim kodumda kullanılan MQTT event handler'ı anlatacak olursak:

gerekli argümanları aldıktan sonra evetn ve client ile handler switch içerisinde kontrol mekanizmasını oluşturur.

````  
    MQTT_EVENT_ANY = -1,
    MQTT_EVENT_ERROR = 0
    MQTT_EVENT_CONNECTED
    MQTT_EVENT_DISCONNECTED
    MQTT_EVENT_SUBSCRIBED
    MQTT_EVENT_UNSUBSCRIBED
    MQTT_EVENT_PUBLISHED
    MQTT_EVENT_DATA
    MQTT_EVENT_BEFORE_CONNECT
    MQTT_EVENT_DELETED
    MQTT_USER_EVENT
````

Alınan `event_id` ile beraber yukarıda paylaştığım durumlara göre handler kontrolünü yapar.

Benim fonksiyonumda `MQTT_EVENT_CONNECTED` ve `MQTT_EVENT_DATA` durumları için kontrol vardır.

MQTT_EVENT_CONNECTED:
    Bu durumda bağlandığına dair log basılır ve MQTT'ye `MQTT_TOPIC_OTA` topic'i ile `esp_mqtt_client_subscribe` fonksiyonu ile abone olunur.

MQTT_EVENT_DATA:
    Bu durumda ise mesaj gelmiş durumdadır. Bunu MQTT buffer'ından alıp kendi değişkenimize çekeriz. Daha sonra bunu `MQTT_RECEIVED_MSG` ile kontrol ederek güncelleme mesajını teyit ederiz.



## MAIN Fonksiyonu içerisinde yapılacaklar

`check_mqtt_update` fonskiyonu ile `main_func` içerisinde polling yaparak güncelleme kontrolü yapılıyor. 

Bu daha sonra profesyonel bir yaklaşım ile değiştirilmelidir.

Daha profesyonel bir yaklaşım için:
    [BAKINIZ!](/docs/FreeRTOS_Queue.md)


---


#### LOCAL HOST ile MQTT Broker kullanımı:

Bu kullanım senaryosu yerel bilgisayarında senaryoları denememiz için çok uygundur.

Bilgisayarımmıza Mosquitto MQTT Broker servisini kuruyoruz.

```
netstat -ano | findstr ":1883"

```

Kurduktan sonra bu komutu cmd'ye yazıyoruz. Bu komut ile hangi ip'de mqtt broker var öğreniriz.

```
    TCP    0.0.0.0:1883           0.0.0.0:0              LISTENING       17868
    TCP    [::]:1883              [::]:0                 LISTENING       17868 
```

Aldığımız sonuca göre localhost'da 0.0.0.0 yani tüm ağ arayüzlerinde 1883 portunda dinleme yapıyor.

Bu pek sağlıklı değil, bunun yerine mosquitto config dosyasında bazı düzenlemeler yapalım

##### Localhost'daki mosquitto ip adresini düzeltme

`C:\Program Files\Mosquitto\` yolundaki `mosquitto.conf` dosyasını yönetici olarak çalıştırın ve içerisinde şu kodları yazın:

```
    bind_address 10.197.1.198
    port 1883
```

Daha sonra bu yolda bir powershell penceresi açın ve bu komutları sırayla girin:

`start cmd -Verb RunAs`

açılan cmd ekranında mosquitto'yu tekrar çalıştırın.

`net stop mosquitto`
`net start mosquitto`

daha sonra cmd üzerinden `netstat -ano | findstr ":1883"` komutunu tekrar girerek kontrol edelim.

sonuç: `TCP    10.197.1.198:1883      0.0.0.0:0              LISTENING       4936`

En son olarak MQTT Explorer uygulaması ile giriş yapalım. Artık Yerel MQTT sunucu üzerinden publish yapabiliriz.

---




