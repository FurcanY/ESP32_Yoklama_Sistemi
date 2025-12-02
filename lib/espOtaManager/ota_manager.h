#ifndef OTA_MANAGER_H
#define OTA_MANAGER_H

#include "esp_err.h"

// Değişkenleri dışarıdan okunabilir yapıyoruz
extern char new_version_tag[32];

// Fonksiyon Tanımları
void wifi_init_sta(void);
esp_err_t check_github_update(void);
void run_ota_with_progress(void);
void ota_update_check(void);

#endif