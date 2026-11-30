
#ifndef TUYA_CLIENT_H
#define TUYA_CLIENT_H

#include <Arduino.h>

class TuyaClient {
public:

    bool begin(
        const char* clientId,
        const char* clientSecret,
        const char* serverUrl = "https://openapi.tuyaeu.com"
    );

    bool getAccessToken();

    bool sendProperty(
        const char* deviceId,
        const char* propertyCode,
        bool value
    );

    bool addDevice(
        const char* name,
        const char* deviceId,
        const char* propertyCode
    );

    // Удаление устройства по ID
    bool removeDevice(const char* deviceId);

    uint8_t getDeviceCount() const {
        return _deviceCount;
    }

    bool getDeviceInfo(
        uint8_t index,
        String& name,
        String& deviceId,
        String& propertyCode
    ) const {
        if (index >= _deviceCount) {
            return false;
        }

        name = _devices[index].name;
        deviceId = _devices[index].deviceId;
        propertyCode = _devices[index].propertyCode;

        return true;
    }

    // Чтение реального состояния свойства устройства из Tuya Cloud
    bool getDeviceState(
        const char* deviceId,
        const char* propertyCode,
        bool& state
    );

    bool setDevice(
        const char* name,
        bool value
    );

    bool isTokenValid() const;

    String getLastError() const;

private:

    static const uint8_t MAX_DEVICES = 20;

    struct Device {
        String name;
        String deviceId;
        String propertyCode;
    };

    Device _devices[MAX_DEVICES];
    uint8_t _deviceCount = 0;

    String _clientId;
    String _clientSecret;
    String _serverUrl;

    String _accessToken;
    String _refreshToken;
    String _lastError;

    unsigned long _tokenExpireAt = 0;

    bool requestToken();

    String createSignature(
        const String& timestamp,
        const String& nonce,
        const String& stringToSign
    );
};

#endif
