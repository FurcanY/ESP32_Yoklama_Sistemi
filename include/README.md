
This directory is intended for project header files.

Buraya config.h dosyasını eklemeniz gereklidir.

```c

    #ifndef CONFIG_H
    #define CONFIG_H

    // --- WIFI AYARLARI ---
    #define WIFI_SSID       ""
    #define WIFI_PASS       ""

    // --- GITHUB AYARLARI ---
    #define GITHUB_REPO_URL ""
    #define GITHUB_TOKEN   "" 
    #define BINARY_FILENAME "firmware.bin" // İndirilecek dosya adı

    // --- MQTT AYARLARI ---
    #define MQTT_BROKER_URI     "" 
    #define MQTT_PORT           1883
    #define MQTT_USERNAME       ""
    #define MQTT_PASSWORD       ""


    #define MQTT_TOPIC_OTA        ""      // OTA için abone olunacak konu
    #define MQTT_RECEIVED_MSG     ""                 // OTA mesajı içeriği

    // 1. Sensör verilerini buraya atacağız 
    #define TOPIC_DATA          ""
    // 2. Konfigürasyon istemek için buraya yazacağız
    #define TOPIC_CONFIG_GET    ""
    // 3. Konfigürasyon cevabını buradan dinleyeceğiz
    #define TOPIC_CONFIG_SET    ""


    // --- DATABASE AYARLARI ---
    #define NVS_NAMESPACE       ""
    #define DATABASE_URL        ""
    #define DATABASE_KEY        ""


    // --- VERSIYON ---
    #define SOFTWARE_VERSION "v1.0.0"




    #endif

````