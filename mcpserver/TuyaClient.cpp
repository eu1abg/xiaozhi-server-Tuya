
#include "TuyaClient.h"

#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <mbedtls/md.h>

static const char* TOKEN_PATH = "/v1.0/token?grant_type=1";

static const char* EMPTY_BODY_HASH =
    "e3b0c44298fc1c149afbf4c8996fb924"
    "27ae41e4649b934ca495991b7852b855";


bool TuyaClient::begin(
    const char* clientId,
    const char* clientSecret,
    const char* serverUrl
) {
    _clientId = clientId;
    _clientSecret = clientSecret;
    _serverUrl = serverUrl;

    _serverUrl.trim();

    if (_serverUrl.endsWith("/")) {
        _serverUrl.remove(_serverUrl.length() - 1);
    }

    _accessToken = "";
    _refreshToken = "";
    _lastError = "";
    _tokenExpireAt = 0;

    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "Wi-Fi не подключен";
        return false;
    }

    return getAccessToken();
}


bool TuyaClient::getAccessToken() {
    if (isTokenValid()) {
        return true;
    }

    return requestToken();
}


bool TuyaClient::isTokenValid() const {
    return _accessToken.length() > 0 &&
           (long)(millis() - _tokenExpireAt) < 0;
}


String TuyaClient::getLastError() const {
    return _lastError;
}


// =============================================================
// ДОБАВЛЕНИЕ УСТРОЙСТВА
// =============================================================

bool TuyaClient::addDevice(
    const char* name,
    const char* deviceId,
    const char* propertyCode
) {
    if (!name || !deviceId || !propertyCode) {
        _lastError = "Не указаны параметры устройства";
        return false;
    }

    if (strlen(name) == 0 ||
        strlen(deviceId) == 0 ||
        strlen(propertyCode) == 0) {
        _lastError = "Пустое название, ID или код свойства";
        return false;
    }

    for (uint8_t i = 0; i < _deviceCount; i++) {
        if (_devices[i].name.equalsIgnoreCase(name)) {
            _devices[i].deviceId = deviceId;
            _devices[i].propertyCode = propertyCode;

            Serial.print("[Tuya] Обновлено устройство: ");
            Serial.println(name);

            _lastError = "";
            return true;
        }
    }

    if (_deviceCount >= MAX_DEVICES) {
        _lastError = "Превышено количество устройств";
        return false;
    }

    _devices[_deviceCount].name = name;
    _devices[_deviceCount].deviceId = deviceId;
    _devices[_deviceCount].propertyCode = propertyCode;

    _deviceCount++;

    Serial.print("[Tuya] Добавлено устройство: ");
    Serial.println(name);

    _lastError = "";
    return true;
}


// =============================================================
// УДАЛЕНИЕ УСТРОЙСТВА ПО DEVICE ID
// =============================================================

bool TuyaClient::removeDevice(const char* deviceId) {
    if (deviceId == nullptr || strlen(deviceId) == 0) {
        _lastError = "Не указан Device ID для удаления";
        return false;
    }

    for (uint8_t i = 0; i < _deviceCount; i++) {

        if (_devices[i].deviceId == deviceId) {

            String removedName = _devices[i].name;

            // Сдвигаем все последующие устройства на одну позицию влево
            for (uint8_t j = i; j < _deviceCount - 1; j++) {
                _devices[j] = _devices[j + 1];
            }

            // Очищаем последнюю освободившуюся запись
            _devices[_deviceCount - 1].name = "";
            _devices[_deviceCount - 1].deviceId = "";
            _devices[_deviceCount - 1].propertyCode = "";

            _deviceCount--;

            Serial.print("[Tuya] Удалено устройство: ");
            Serial.println(removedName);

            _lastError = "";
            return true;
        }
    }

    _lastError = "Устройство с таким Device ID не найдено: ";
    _lastError += deviceId;

    return false;
}


// =============================================================
// УПРАВЛЕНИЕ УСТРОЙСТВОМ ПО НАЗВАНИЮ
// =============================================================

bool TuyaClient::setDevice(const char* name, bool state) {
    if (!name) {
        _lastError = "Не указано название устройства";
        return false;
    }

    for (uint8_t i = 0; i < _deviceCount; i++) {
        if (_devices[i].name.equalsIgnoreCase(name)) {
            return sendProperty(
                _devices[i].deviceId.c_str(),
                _devices[i].propertyCode.c_str(),
                state
            );
        }
    }

    _lastError = "Устройство не найдено: ";
    _lastError += name;

    return false;
}


// =============================================================
// СОЗДАНИЕ ПОДПИСИ HMAC-SHA256 ДЛЯ ПОЛУЧЕНИЯ ТОКЕНА
// =============================================================

String TuyaClient::createSignature(
    const String& timestamp,
    const String& nonce,
    const String& stringToSign
) {
    String payload =
        _clientId +
        timestamp +
        nonce +
        stringToSign;

    byte hash[32];

    const mbedtls_md_info_t* mdInfo =
        mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if (mdInfo == nullptr) {
        _lastError = "Ошибка инициализации SHA256";
        return "";
    }

    int result = mbedtls_md_hmac(
        mdInfo,
        (const unsigned char*)_clientSecret.c_str(),
        _clientSecret.length(),
        (const unsigned char*)payload.c_str(),
        payload.length(),
        hash
    );

    if (result != 0) {
        _lastError = "Ошибка вычисления HMAC-SHA256";
        return "";
    }

    String signature;
    const char hex[] = "0123456789ABCDEF";

    for (int i = 0; i < 32; i++) {
        signature += hex[(hash[i] >> 4) & 0x0F];
        signature += hex[hash[i] & 0x0F];
    }

    return signature;
}


// =============================================================
// ПОЛУЧЕНИЕ ТОКЕНА TUYA CLOUD
// =============================================================

bool TuyaClient::requestToken() {

    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "Wi-Fi не подключен";
        return false;
    }

    WiFiClientSecure secureClient;
    secureClient.useBuiltinCACertBundle();

    HTTPClient http;

    String url = _serverUrl + TOKEN_PATH;

    if (!http.begin(secureClient, url)) {
        _lastError = "Не удалось создать HTTPS соединение";
        return false;
    }

    String timestamp =
        String((unsigned long long)time(nullptr) * 1000ULL);

    char nonceBuffer[17];

    snprintf(
        nonceBuffer,
        sizeof(nonceBuffer),
        "%08lX%08lX",
        (unsigned long)esp_random(),
        (unsigned long)esp_random()
    );

    String nonce = nonceBuffer;

    String stringToSign =
        "GET\n" +
        String(EMPTY_BODY_HASH) +
        "\n\n" +
        TOKEN_PATH;

    String signature = createSignature(
        timestamp,
        nonce,
        stringToSign
    );

    if (signature.length() == 0) {
        http.end();
        return false;
    }

    http.addHeader("client_id", _clientId);
    http.addHeader("sign", signature);
    http.addHeader("sign_method", "HMAC-SHA256");
    http.addHeader("t", timestamp);
    http.addHeader("nonce", nonce);
    http.addHeader("lang", "en");

    int httpCode = http.GET();

    if (httpCode <= 0) {
        _lastError = "Ошибка HTTPS: " + http.errorToString(httpCode);
        http.end();
        return false;
    }

    String response = http.getString();
    http.end();

   // Serial.println("[Tuya] Ответ сервера:");
   // Serial.println(response);

Serial.println("[Tuya] Ответ сервера получен.");

    DynamicJsonDocument doc(2048);

    DeserializationError error = deserializeJson(doc, response);

    if (error) {
        _lastError = "Ошибка разбора JSON";
        return false;
    }

    if (httpCode != HTTP_CODE_OK || !doc["success"].as<bool>()) {
        _lastError = doc["msg"].as<String>();

        if (_lastError.length() == 0) {
            _lastError = "Ошибка авторизации Tuya";
        }

        return false;
    }

    JsonObject result = doc["result"];

    _accessToken = result["access_token"].as<String>();
    _refreshToken = result["refresh_token"].as<String>();

    unsigned long expireTime =
        result["expire_time"] | (unsigned long)0;

    if (expireTime == 0) {
        expireTime = result["expire"] | (unsigned long)0;
    }

    if (_accessToken.length() == 0 || expireTime == 0) {
        _lastError = "Сервер не вернул токен или срок действия";
        return false;
    }

    if (expireTime > 60) {
        expireTime -= 60;
    }

    _tokenExpireAt = millis() + expireTime * 1000UL;

    _lastError = "";

    Serial.println("[Tuya] Авторизация успешна!");
    Serial.println("[Tuya] Токен получен.");

    return true;
}


// =============================================================
// ЧТЕНИЕ РЕАЛЬНОГО СОСТОЯНИЯ УСТРОЙСТВА ИЗ TUYA CLOUD
// =============================================================

bool TuyaClient::getDeviceState(
    const char* deviceId,
    const char* propertyCode,
    bool& state
) {
    if (!deviceId || !propertyCode) {
        _lastError = "Не указан ID устройства или код свойства";
        return false;
    }

    if (!getAccessToken()) {
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "Wi-Fi не подключен";
        return false;
    }

    String path = "/v1.0/iot-03/devices/";
    path += deviceId;
    path += "/status";

    String bodyHashHex = EMPTY_BODY_HASH;

    char timestampBuffer[24];

    snprintf(
        timestampBuffer,
        sizeof(timestampBuffer),
        "%llu",
        (unsigned long long)time(nullptr) * 1000ULL
    );

    String timestamp = timestampBuffer;

    String stringToSign =
        "GET\n" +
        bodyHashHex +
        "\n\n" +
        path;

    String payload =
        _clientId +
        _accessToken +
        timestamp +
        stringToSign;

    byte signatureHash[32];

    const mbedtls_md_info_t* mdInfo =
        mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if (mdInfo == nullptr) {
        _lastError = "Ошибка SHA256";
        return false;
    }

    int result = mbedtls_md_hmac(
        mdInfo,
        (const unsigned char*)_clientSecret.c_str(),
        _clientSecret.length(),
        (const unsigned char*)payload.c_str(),
        payload.length(),
        signatureHash
    );

    if (result != 0) {
        _lastError = "Ошибка создания подписи Tuya";
        return false;
    }

    String signature;
    const char hex[] = "0123456789ABCDEF";

    for (int i = 0; i < 32; i++) {
        signature += hex[(signatureHash[i] >> 4) & 0x0F];
        signature += hex[signatureHash[i] & 0x0F];
    }

    WiFiClientSecure secureClient;
    secureClient.useBuiltinCACertBundle();

    HTTPClient http;

    String url = _serverUrl + path;

    if (!http.begin(secureClient, url)) {
        _lastError = "Не удалось создать HTTPS соединение";
        return false;
    }

    http.addHeader("client_id", _clientId);
    http.addHeader("access_token", _accessToken);
    http.addHeader("sign", signature);
    http.addHeader("sign_method", "HMAC-SHA256");
    http.addHeader("t", timestamp);

    int httpCode = http.GET();

    if (httpCode <= 0) {
        _lastError = "Ошибка HTTPS: " + http.errorToString(httpCode);
        http.end();
        return false;
    }

    String response = http.getString();
    http.end();

    DynamicJsonDocument doc(4096);

    DeserializationError error =
        deserializeJson(doc, response);

    if (error) {
        _lastError = "Ошибка разбора ответа статуса Tuya";
        return false;
    }

    if (httpCode != HTTP_CODE_OK ||
        !doc["success"].as<bool>()) {

        _lastError = doc["msg"].as<String>();

        if (_lastError.length() == 0) {
            _lastError = "Tuya не вернула состояние устройства";
        }

        Serial.print("[Tuya] Ошибка чтения состояния: ");
        Serial.println(_lastError);

        return false;
    }

    JsonArray statusArray = doc["result"].as<JsonArray>();

    if (statusArray.isNull()) {
        _lastError = "В ответе Tuya отсутствует список состояний";
        return false;
    }

    for (JsonObject item : statusArray) {

        const char* code = item["code"];

        if (code == nullptr) {
            continue;
        }

        if (strcmp(code, propertyCode) == 0) {

            if (!item["value"].is<bool>()) {
                _lastError = "Свойство устройства не является Boolean";
                return false;
            }

            state = item["value"].as<bool>();

            _lastError = "";

            Serial.print("[Tuya] Состояние ");
            Serial.print(deviceId);
            Serial.print(" / ");
            Serial.print(propertyCode);
            Serial.print(": ");
            Serial.println(state ? "ON" : "OFF");

            return true;
        }
    }

    _lastError = "Свойство не найдено в ответе Tuya: ";
    _lastError += propertyCode;

    return false;
}


// =============================================================
// ОТПРАВКА КОМАНДЫ УПРАВЛЕНИЯ УСТРОЙСТВОМ TUYA
// =============================================================

bool TuyaClient::sendProperty(
    const char* deviceId,
    const char* propertyCode,
    bool value
) {
    if (!deviceId || !propertyCode) {
        _lastError = "Не указан ID устройства или код свойства";
        return false;
    }

    if (!getAccessToken()) {
        return false;
    }

    if (WiFi.status() != WL_CONNECTED) {
        _lastError = "Wi-Fi не подключен";
        return false;
    }

    String path = "/v2.0/cloud/thing/";
    path += deviceId;
    path += "/shadow/properties/issue";

    String properties = "{\"";
    properties += propertyCode;
    properties += "\":";
    properties += value ? "true" : "false";
    properties += "}";

    String body = "{\"properties\":\"";

    for (size_t i = 0; i < properties.length(); i++) {
        if (properties[i] == '"' || properties[i] == '\\') {
            body += '\\';
        }
        body += properties[i];
    }

    body += "\"}";

    byte bodyHash[32];

    const mbedtls_md_info_t* mdInfo =
        mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);

    if (mdInfo == nullptr) {
        _lastError = "Ошибка SHA256";
        return false;
    }

    int result = mbedtls_md(
        mdInfo,
        (const unsigned char*)body.c_str(),
        body.length(),
        bodyHash
    );

    if (result != 0) {
        _lastError = "Ошибка вычисления SHA256 тела";
        return false;
    }

    String bodyHashHex;
    const char hexLower[] = "0123456789abcdef";

    for (int i = 0; i < 32; i++) {
        bodyHashHex += hexLower[(bodyHash[i] >> 4) & 0x0F];
        bodyHashHex += hexLower[bodyHash[i] & 0x0F];
    }

    char timestampBuffer[24];

    snprintf(
        timestampBuffer,
        sizeof(timestampBuffer),
        "%llu",
        (unsigned long long)time(nullptr) * 1000ULL
    );

    String timestamp = timestampBuffer;

    String stringToSign =
        "POST\n" +
        bodyHashHex +
        "\n\n" +
        path;

    Serial.println("========== TUYA SIGN DEBUG ==========");
    Serial.print("HTTP method: ");
    Serial.println("POST");
    Serial.print("Path: ");
    Serial.println(path);
    Serial.print("Body: ");
    Serial.println(body);
    Serial.print("Timestamp: ");
    Serial.println(timestamp);
    Serial.print("Body SHA256: ");
    Serial.println(bodyHashHex);
    Serial.println("StringToSign:");
    Serial.println(stringToSign);
    Serial.println("======================================");

    String payload =
        _clientId +
        _accessToken +
        timestamp +
        stringToSign;

    byte signatureHash[32];

    result = mbedtls_md_hmac(
        mdInfo,
        (const unsigned char*)_clientSecret.c_str(),
        _clientSecret.length(),
        (const unsigned char*)payload.c_str(),
        payload.length(),
        signatureHash
    );

    if (result != 0) {
        _lastError = "Ошибка создания подписи Tuya";
        return false;
    }

    String signature;
    const char hex[] = "0123456789ABCDEF";

    for (int i = 0; i < 32; i++) {
        signature += hex[(signatureHash[i] >> 4) & 0x0F];
        signature += hex[signatureHash[i] & 0x0F];
    }

    WiFiClientSecure secureClient;
    secureClient.useBuiltinCACertBundle();

    HTTPClient http;

    String url = _serverUrl + path;

    if (!http.begin(secureClient, url)) {
        _lastError = "Не удалось создать HTTPS соединение";
        return false;
    }

    http.addHeader("client_id", _clientId);
    http.addHeader("access_token", _accessToken);
    http.addHeader("sign", signature);
    http.addHeader("sign_method", "HMAC-SHA256");
    http.addHeader("t", timestamp);
    http.addHeader("Content-Type", "application/json");

    int httpCode = http.POST(body);

    if (httpCode <= 0) {
        _lastError = "Ошибка HTTPS: " + http.errorToString(httpCode);
        http.end();
        return false;
    }

    String response = http.getString();
    http.end();

    DynamicJsonDocument doc(2048);

    DeserializationError error =
        deserializeJson(doc, response);

    if (error) {
        _lastError = "Ошибка разбора ответа Tuya";
        return false;
    }

    if (httpCode != HTTP_CODE_OK ||
        !doc["success"].as<bool>()) {

        _lastError = doc["msg"].as<String>();

        if (_lastError.length() == 0) {
            _lastError = "Tuya отклонила команду";
        }

        return false;
    }

    _lastError = "";

    Serial.println("[Tuya] Команда успешно отправлена!");

    return true;
}
