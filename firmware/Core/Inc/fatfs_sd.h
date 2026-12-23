#ifndef FATFS_SD_H
#define FATFS_SD_H

#include "diskio.h"
#include "stm32f4xx_hal.h"

DSTATUS SD_disk_initialize(BYTE drv);
DSTATUS SD_disk_status(BYTE drv);
DRESULT SD_disk_read(BYTE drv, BYTE *buff, DWORD sector, UINT count);
DRESULT SD_disk_write(BYTE drv, const BYTE *buff, DWORD sector, UINT count);
DRESULT SD_disk_ioctl(BYTE drv, BYTE ctrl, void *buff);

#endif /* FATFS_SD_H */
