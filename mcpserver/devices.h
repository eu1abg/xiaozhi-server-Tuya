#ifndef DEVICES_H
#define DEVICES_H

#include <Arduino.h>

// =============================================================
// СПИСОК УСТРОЙСТВ SMART LIFE
// Чтобы добавить устройство, скопируйте одну строку и измените
// название, Device ID и код свойства (обычно switch_1).
// =============================================================

struct TuyaDeviceConfig {
  const char* name;
  const char* deviceId;
  const char* propertyCode;
};

static const TuyaDeviceConfig TUYA_DEVICES[] = {
 // {"кондишен", "1111111111", "switch_1"},
 // {"балкон", "111111111", "switch_1"},
 // {"обогреватель зал", "11111111", "switch_1"},
 //{"сушилка филамента", "11111", "switch_1"},
 //{"подсветка в зале", "11111", "switch_1"},
  //{"3 д принтер", "111111", "switch_1"},
};

static const size_t TUYA_DEVICE_COUNT =
  sizeof(TUYA_DEVICES) / sizeof(TUYA_DEVICES[0]);

#endif // DEVICES_H
