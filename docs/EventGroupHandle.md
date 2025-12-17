# EventGroupHandle

Yazılımsal olarak RAM tabanlı senkronizasyon mekanizması oluşturur

32 Bitlik flag bit alanı oluşturur.

    bit31 bit30 ... bit2 bit1 bit0

Ber bit bir durumu, olayı veya bir işin tamamlandığını temsil edebilir. Bir task bu flag bitlerine göre devam edebilir veya bekleyebilir.

## EventGroupHandle_t 

RAM'de tutulan Evetn Group objesinin adresini (handle) tutan yapıdır.

- 32 bitlik event değeri tutar.
- Bekleyen task listeleri tutar.
- Zaman aşımı bilgileri tutar.

```c
    EventGroupHandle_t myHandle = xEventGroupCreate();

```

`xEventGroupCreate();` çağırıldığında FreeRTOS heap'inde şunlar oluşmaktadır.

- 32-bit event flag değişkeni
- Bu event’i bekleyen task’lerin listesi
- Senkronizasyon bilgileri

## EventGroupSetBits

Bu fonskyion oluşturulan EventGroupHandle flag bitlerini set (1) yapmayı sağlar.

```c
    EventGroupSetBits(myHandle,BIT0);
```

Yukarıdaki fonksiyon sayesinde myHandle EventGroupHandle 32 bitlik flag bitlerinden ilk bitini 1 yapmış olduk.

```c
    #define BIT0 (1<<0)
    #define BIT1 (1<<2)
```
32bit flag'in tüm bitlerine kolay bir şekilde ulaşmak için bit shift mantığı ile kolayca erişim yapabiliyoruz.

## xEventGroupClearBits

```c
    xEventGroupClearBits(myHandle,BIT0);
```

Bu fonksiyon da istenilen biti clear (0) etmemizi sağlıyor.

## xEventGroupWaitBits

Bu fonksiyon tüm olayı oluşturan fonksiyon diyebiliriz. istenilen flag bit durumu olasıya kadar task bekletmeyi gerçekleştirir.

```c
    EventBits_t xEventGroupWaitBits(const EventGroupHandle_t xEventGroup,
                                const EventBits_t uxBitsToWaitFor,
                                const BaseType_t xClearOnExit,
                                const BaseType_t xWaitForAllBits,
                                TickType_t xTicksToWait );
```

- **xEventGroup**: Oluşturulan handle'dır
- **uxBitsToWaitFor**: Beklenen bit veya bitlerdir (BIT0 | BIT1)
- **xClearOnExit**: Beklenen koşul gerçekleştiğinde ilgili bitlerin otomatik olarak temizlenip temizlenmeyeceğini belirler
- **xWaitForAllBits**: Belirtilen tüm bitlerin aynı anda 1 olması gerekiyorsa (AND) pdTrue, sadece bir bitin 1 olması yetiyorsa (OR) pdFalse olması gerekir.
- **xTicksToWait**: Beklenen koşul gerçekleşmezse task maksimum ne kadar süre bloke edileceğini belirler. (tick cinsinden)

```c

    EventGroupHandle_t myHandle;
    EventBits_t uxBits; // geri dönüş için kullanılır.

    #define WIFI_CONNECTED    (1 << 0)
    #define DATA_READY    (1 << 1)

    void DataSendTask(void *pvParameters)
    {
        // WiFi bağlı VE veri hazır olmasını bekle
        uxBits = xEventGroupWaitBits(
            myHandle,                      // Hangi olay grubu
            WIFI_CONNECTED | DATA_READY,   // Bu iki biti bekle
            pdTRUE,                        // Koşul sağlanınca bitleri temizle
            pdTRUE,                        // HER İKİ bit de 1 olmalı
            pdMS_TO_TICKS(5000)            // 5 saniye bekle
        );
        
        // İstenen bitlerin hepsi set olduysa
        if((uxBits & (WIFI_CONNECTED | DATA_READY)) == 
        (WIFI_CONNECTED | DATA_READY))
        {
            // Veri gönderimi yap
        }
        else
        {
            // Timeout oldu, hata işle
        }
    }
```

Yukarıdaki kodda sırasıyla şunları işledik.

1) İlk olarak wifi connect işlemleri yapıldığını varsayarak ilerledik.
2) wifi bağlantısı varsa  `WIFI_CONNECTED` biti 1 olur ve gönderilecek veri hazırsa `DATA_READY` biti 1 olur.
3) Bu koşul bitlerinin sağlaması ile temizlenmesini 3. argümandaki `pdTRUE` ile ayarlardık.
4) Bu iki bitin de 1 olduğu durumda yani AND mantığında bekleme işleminin bitmesini 4. argümandaki `pdTRUE` ile ayarlardık.
5) en sonda ise 5 saniye task bekletmesi ayarladık.

`uxBits` değeri ise  `xEventGroupWaitBits` fonksiyonunun return değerini tutar. Bu değer 32bitlik flag durumlarının anlık durumunu gösterir. Burada dikkat edilmesi gereken koşul sağlanmasından sonra bitler clear edilmeden önceki durumunu gösterir.

```
1. Fonksiyon çağrılır
2. Bitler kontrol edilir
3. Koşul sağlandı mı?
   ↓ EVET
4. ✓ Olay grubunun o anki hali uxDonusDegeri'ne KOPYALANIR
5. ✓ SONRA bitler temizlenir (eğer xClearOnExit = pdTRUE ise)
6. ✓ Fonksiyon return eder

```

`uxBits & (WIFI_CONNECTED | DATA_READY)`  ile bit mask işlemi yapılır, böylece bizim için anlamlı olan bitler ile kontrol sağlarız.

```
uxBits                      = 0x003
WIFI_CONNECTED | DATA_READY = 0x003
AND                         
SONUÇ:                      = 0x003


```

Yani istenilen bitler set olmamışsa if state içerisinde 0x03 değerine ulaşılmayacak ve else durumuna geçilecektir. Böylece veri gönderimine hazır olunmadığından gerekli önlemler alınabilir hale gelecektir.


