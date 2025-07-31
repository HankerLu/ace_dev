#ifndef __SDCARD_H
#define __SDCARD_H

#include "esp_vfs_fat.h"
#include "sdmmc_cmd.h"
#include "driver/sdmmc_host.h"

void SDCard_Init(void);

#endif
