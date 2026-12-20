#ifndef SCANNER_H
#define SCANNER_H
#include "pkg.h"

#define SCAN_MAX 512

/* Сканирует /mnt/usb0, /mnt/usb1, /data/pkg (глубина до 2). Возвращает число найденных. */
int scan_all(PkgInfo *out, int cap);
#endif
