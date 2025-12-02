
This directory is intended for project header files.

Buraya config.h dosyasını eklemeniz gereklidir.

````

    #ifndef CONFIG_H
    #define CONFIG_H

    // --- WIFI AYARLARI ---
    #define WIFI_SSID       "wifi isim"
    #define WIFI_PASS       ""

    // --- GITHUB AYARLARI ---
    #define GITHUB_REPO_URL ""
    #define GITHUB_TOKEN   "" 
    #define BINARY_FILENAME ""

    // --- MQTT AYARLARI ---
    #define MQTT_BROKER_URI     "" 
    #define MQTT_PORT           1883
    #define MQTT_USERNAME       ""
    #define MQTT_PASSWORD       ""

    #define MQTT_TOPIC_OTA      ""  // OTA için abone olunacak konu
    #define MQTT_RECEIVED_MSG   "" // OTA mesajı içeriği


    // --- VERSIYON ---
    #define SOFTWARE_VERSION ""

    #endif

````