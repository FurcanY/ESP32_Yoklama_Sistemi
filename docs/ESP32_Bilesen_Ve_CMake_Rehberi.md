# ESP32 Proje Yapısı, Bluetooth Sorunu ve CMakeLists.txt Rehberi

Bu döküman, projenizde yaşadığımız derleme (compilation) hatalarının nedenini, neden `lib` klasöründen `components` klasörüne geçiş yaptığımızı ve bu süreçte `CMakeLists.txt` dosyalarının nasıl yapılandırıldığını anlatmak için hazırlanmıştır.

## 1. Sorun 

Projenizin ilk halinde, Bluetooth ve diğer modüller (MQTT, OTA vb.) `lib` klasörü altındaydı. ESP32 için PlatformIO kullanırken iki farklı yapı vardır:

1.  **Arduino Style (Basit):** Kütüphaneler `lib` altındadır, derleyici (compiler) bunları otomatik bulmaya çalışır. Ancak karmaşık bağımlılıkları (örn: Bluetooth kütüphanesinin NVS'e, NVS'in WiFi'a ihtiyacı olması gibi) çözmekte zorlanır.
2.  **ESP-IDF Component Style (Profesyonel):** Her modül bir "Bileşen" (Component) olarak kabul edilir. Her bileşen kendi bağımlılıklarını açıkça belirtir.

**Hatanın Sebebi:**

`bluetoothManager` gibi modülleriniz, ESP-IDF'in derin sistem kütüphanelerine (`esp_bt`, `nvs_flash`, `esp_gap_ble_api` vb.) ihtiyaç duyuyordu. `lib` klasöründe olduğunda, derleyici bu sistem kütüphanelerini `bluetoothManager`'a doğru şekilde "link"leyemedi (bağlayamadı). Bu yüzden sürekli *"header file not found"* veya *"implicit declaration"* hataları aldık.

---

## 2. Neden `components` Klasörü ?

ESP-IDF (Espressif IoT Development Framework), **Bileşen Tabanlı (Component-Based)** bir yapı kullanır.

*   `components/` klasörü altına koyduğumuz her klasör, ESP-IDF tarafından otomatik olarak "Proje Bileşeni" olarak tanınır.
*   Bu yapı bize **CMake Build Sistemi** üzerinde tam kontrol verir.
*   Hangi modülün kime ihtiyacı olduğunu açıkça belirtebiliriz (Dependency Injection).

Bu yüzden, `lib` altındaki tüm klasörleri `components` altına taşıdık ve her biri için özel bir `CMakeLists.txt` yazdık.

---

## 3. CMakeLists.txt Rehberi

Her bileşenin (örneğin `espMQTT`) içinde bir `CMakeLists.txt` dosyası oluşturduk. Bu dosya, derleyiciye şu 3 sorunun cevabını verir:

1.  Bu bileşenin kaynak kodları (.c) nerede?
2.  Bu bileşenin başlık dosyaları (.h) nerede?
3.  **Bu bileşen çalışmak için başka hangi bileşenlere ihtiyaç duyuyor?** (En kritik kısım)

### Örnek Dosya Üzerinden İnceleme

Örneğin `bluetoothManager/CMakeLists.txt` dosyasını inceleyelim:

```cmake
idf_component_register(
    SRCS "bluetooth_manager.c"
    INCLUDE_DIRS "."
    REQUIRES handleManager nvs_flash bt esp_system esp_timer
)
```

#### Komutların Anlamları:

*   **`idf_component_register`**: Bu, ESP-IDF'in fonksiyonudur. Bileşeni sisteme kaydeder.
*   **`SRCS "bluetooth_manager.c"`**: Derlenecek kaynak dosyaları listeler. Eğer birden fazla dosya varsa boşlukla ayrılarak yazılır.
*   **`INCLUDE_DIRS "."`**: `.h` (Header) dosyalarının nerede olduğunu belirtir. `.` nokta işareti "bu klasörün içi" demektir. Böylece başka bir yerden kod `#include "bluetooth_manager.h"` dediğinde bulabilir.
*   **`REQUIRES ...` (Çözümün Anahtarı)**:
    *   Bu satır, *"Benim bu kodumun çalışması için şu sistem parçalarına ihtiyacım var"* demektir.
    *   Bizim yaşadığımız sorunda `nvs_flash`, `bt` (Bluetooth), `esp_system` gibi kütüphaneleri buraya eklemediğimiz için kod derlenmiyordu.
    *   `handleManager`'ı da buraya ekledik çünkü kodumuz `handle_manager.h`'ı include ediyordu.

### REQUIRES vs PRIV_REQUIRES Farkı

Bazı dosyalarda (örn. `espDatabase`) `PRIV_REQUIRES` kullandık veya kullanmayı denedik.

*   **`REQUIRES` (Public):** Eğer sizin `.h` dosyanızda başka bir kütüphanenin `.h` dosyası include ediliyorsa (yani dışarıya yansıyorsa), o kütüphaneyi `REQUIRES` içine yazmalısınız.
*   **`PRIV_REQUIRES` (Private):** Eğer o kütüphaneyi sadece `.c` dosyanızda (implementasyon içinde) kullanıyorsanız ve dışarıya yansımıyorsa, `PRIV_REQUIRES` kullanabilirsiniz.

*Basitlik adına çoğu zaman `REQUIRES` kullanmak güvenli bir yoldur.*

---

## 4. Özet: Nasıl Çözdük?

1.  **Taşıma:** `lib/` altındaki klasörleri `components/` altına taşıdık (Standart ESP-IDF yapısı).
2.  **Tanımlama:** Her klasöre `CMakeLists.txt` ekledik.
3.  **Bağlama (Linking):** Her `CMakeLists.txt` içine, o modülün kullandığı tüm sistem kütüphanelerini (`nvs_flash`, `esp_wifi`, `json`, `esp-tls` vb.) `REQUIRES` kısmına tek tek yazdık.
4.  **Temizlik:** Gereksiz include dosyalarını (`mqttManager` içinde kullanılmayan `esp_wifi.h` gibi) koddan temizledik.
5.  **Konfigürasyon:** `sdkconfig.defaults` dosyasına sertifika yönetimi (`CONFIG_MBEDTLS_CERTIFICATE_BUNDLE`) ve Bluetooth ayarlarını ekledik.

Artık projemiz modüler, modern ESP-IDF standartlarına uygun ve derlenebilir bir yapıdadır.

---

## 5. Alternatif: `components` Yerine `lib` Klasörüyle Nasıl Çözülürdü?

Eğer bu `components` yapısına geçmeden, inatla `lib` klasöründe kalarak sorunu çözmek isteseydiniz, şu zorlu ve "manuel" adımları atmanız gerekirdi:

### 1. Kütüphane Bağımlılık Modunu Değiştirmek
PlatformIO'nun standart kütüphane bulucusu, iç içe geçmiş (nested) sistem kütüphanelerini bulmakta genelde yetersiz kalır. Bunu aşmak için `platformio.ini` dosyanıza şu satırı eklemeniz gerekirdi:

```ini
lib_ldf_mode = deep+
```
Bu ayar, PlatformIO'nun her dosyayı ön işleme (pre-process) sokarak `#include` edilen her şeyi taramasını sağlar. Ancak bu işlem derleme süresini ciddi oranda uzatır.

### 2. Main CMake'i Hack'lemek
`lib` altındaki klasörler, ESP-IDF build sistemi için "standart dışı"dır. ESP-IDF'in bunları tanıması için ana `CMakeLists.txt` dosyanıza müdahale etmeniz gerekirdi:

```cmake
# Projenin ana root dizinindeki CMakeLists.txt
cmake_minimum_required(VERSION 3.16.0)
include($ENV{IDF_PATH}/tools/cmake/project.cmake)

# lib klasörünü extra component dizini olarak eklemek
list(APPEND EXTRA_COMPONENT_DIRS "lib/bluetoothManager" "lib/espMQTT") 

project(esp32_project)
```

### 3. library.json Kullanımı
`components` yapısını kullanmadığınız için `CMakeLists.txt`'deki `REQUIRES` gibi bağımlılık yönetimi çalışmayacaktı. Bunun yerine her kütüphane klasörüne (örn. `lib/bluetoothManager`) bir `library.json` dosyası ekleyip bağımlılıkları JSON formatında tanımlamanız gerekirdi:

```json
{
  "name": "bluetoothManager",
  "version": "1.0.0",
  "dependencies": {
    "handleManager": "^1.0.0"
  },
  "build": {
    "libLDFMode": "deep+"
  }
}
```

### Neden Bunu Yapmadık?
Bu yöntem "yamalama" yöntemidir. ESP-IDF gibi karmaşık bir framework kullanırken, framework'ün doğasına (Component yapısı) direnmek yerine onun akışına uymak (Native Components) her zaman daha az hata almanızı sağlar. `lib` yöntemi daha çok Arduino tabanlı basit projeler için uygundur.
