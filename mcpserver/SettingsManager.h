
#ifndef SETTINGS_MANAGER_H
#define SETTINGS_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

struct AppSettings {
    String tuyaAccessId;
    String tuyaAccessSecret;
    String tuyaServerUrl;

    String mcpEndpoint;

    uint32_t deviceStatePollInterval;

    String ntpServer1;
    String ntpServer2;
    String ntpServer3;

    uint16_t ntpSyncTimeoutAttempts;
    uint16_t ntpSyncDelayMs;
};

class SettingsManager {
public:
    bool begin();

    const AppSettings& get() const;

    bool saveTuya(
        const String& accessId,
        const String& accessSecret,
        const String& serverUrl
    );

    bool saveMcp(const String& endpoint);

    bool saveSystem(
        uint32_t pollInterval,
        const String& ntp1,
        const String& ntp2,
        const String& ntp3,
        uint16_t ntpAttempts,
        uint16_t ntpDelay
    );

    // Дополнительные устройства Tuya
    bool addSavedDevice(
        const String& name,
        const String& deviceId,
        const String& propertyCode
    );

    // Удаление дополнительного устройства Tuya
    bool removeSavedDevice(const String& deviceId);

    uint8_t getSavedDeviceCount() const;

    bool getSavedDevice(
        uint8_t index,
        String& name,
        String& deviceId,
        String& propertyCode
    ) const;

    bool isInitialized() const;

private:
    static const uint8_t MAX_SAVED_DEVICES = 20;

    struct SavedDevice {
        String name;
        String deviceId;
        String propertyCode;
    };

    Preferences preferences;
    AppSettings settings;

    SavedDevice savedDevices[MAX_SAVED_DEVICES];
    uint8_t savedDeviceCount = 0;

    bool initialized = false;

    void loadDefaults();
    void loadSavedDevices();
};

#endif
