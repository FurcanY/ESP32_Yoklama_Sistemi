#ifndef BLUETOOTH_MANAGER_H
#define BLUETOOTH_MANAGER_H

#include <stdint.h>
#include <stdbool.h>
#include "esp_err.h"

// Başlatma Fonksiyonu
// Bluetooth stack'ini, Bluedroid'i ve GAP ayarlarını başlatır.
void bluetooth_manager_init(void);

#endif // BLUETOOTH_MANAGER_H