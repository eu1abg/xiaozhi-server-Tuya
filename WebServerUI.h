

#ifndef WEB_SERVER_UI_H
#define WEB_SERVER_UI_H

#include "TuyaClient.h"
#include "SettingsManager.h"

// Вызывается после изменения списка устройств
using DeviceListChangedCallback = void (*)();

void WebServerUI_begin(
    TuyaClient& tuya,
    SettingsManager& settings,
    DeviceListChangedCallback callback = nullptr
);

void WebServerUI_loop();

#endif
