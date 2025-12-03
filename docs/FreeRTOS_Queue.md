# FreeRTOS QUEUE

FreeRTOS Queue *static array* kullanır. RAM üzerinde ayrılmış bitişik bir bellek bloğudur.
- *Base Address:* dizinin RAM'de başlangıç adresidir. 0xFF00 gibi
- *Head Pointer:* verinin yazılacağı offseti tutan pointer
- *Tail Pointer:* verinin okunacağı offseti tutan pointer

Veri Queue'a yazıldığı zaman adrese kopyalanır, *head* pointer bir artırılır. Daha sonra okunacağı zaman *tail* bir artırılır. Head ve tail pointer'ları address'i aşmaması için mod ile bir address alanı içerisinde tutulur.

## Memcpy ve BUS

FreeRTOS *Copy by Value* çalışır. Değişken kuyruğa atıldığı zaman, o değişkenin kendisi RAM'in bir bölgesinden alınıp kuyruk için ayrılan RAM bölgesine kopyalanır.

Bu işlem LSU (Load Store Unit) için fazlaca LOAD, STORE işlemine tekabul eder.

- Kaynaktan register'a çek, daha sonra register'dan queue adresine yaz.
- Bu işlem data bus üzerinde trafik oluşturur.


## Atomicity ve Race Condition

Race condition engellemek için donanım seviyesinde atomicity (Bölünemezlik) sağlanmalıdır.

- Eğer tek çekirdek bir mikrodenetleyici ile çalışılıyorsa interrup'ları kesmek head veya tail değişmeden önce koruma sağlar.
- Eğer çift çekirdek bir mikrodenetleyici ile çalışılıyorsa interrupt kapamak diğer çekirdeği kapamaya yetmez. Burada *spinlock* kullanılır.

### Spinlock
Spinlock, RAM'de tek bir bitlik bayraktır.

- Core 0 kuyruğa erişmek ister.
- RAM'deki "Kilit" bitini kontrol eder.
- Eğer 0 ise 1 yapar ve içeri girer.
- Eğer 1 ise (Core 1 içerideyse), Core 0 olduğu yerde sonsuz bir while döngüsüne girer (Spinning).

> Bu bekleme yazılımsal bir bekleme değildir, donanımsal bir "Bus Locking" olayıdır.

> Bu işlem atomik instruction ile sağlanır. RISC-V işlemcisinde bunun gibi modern instructionlar mevcuttur.

Bellek işlemlerinde bunun gibi durumlarda Çekirdek data bus'u kullandırmayarak race condition sorunlarını ortadan kaldırır.

## Context Switch (Görev Değişimi)

xQueueSend çağırdığında donanımda şunlar olur:

- **Atomic Lock:** İşlemci özel bir assembly komutuyla (Atomic CAS/Test-and-Set) RAM'deki kilit bitini kilitler. Diğer çekirdekler o adrese erişemez.
- **Critical Section:** Kesmeler (Interrupts) donanımsal register üzerinden kapatılır.
- **Memcpy:** Veri, Register'lar üzerinden Load/Store komutlarıyla kaynak adresten kuyruk dizisine taşınır.
- **Pointer Update:** Head adresi aritmetik birim (ALU) tarafından güncellenir.
- **Task Wakeup:** Eğer kuyruktan veri bekleyen bir görev varsa, o görev "Uyuyanlar" listesinden "Hazırlar" listesine taşınır (RAM'deki TCB blokları güncellenir).
- **Unlock:** Kesmeler açılır, Atomic kilit serbest bırakılır.

Daha detay için 
[Bakınız !](https://forums.freertos.org/t/how-tcbs-are-managed-in-freertos/10435)

kendime not: bunun için blog sayfamda yazı çıkabilir.