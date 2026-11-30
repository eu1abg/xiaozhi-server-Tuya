
#include "SettingsManager.h"
#include "config.h"
#include "devices.h"

// =====================================================
// ЗНАЧЕНИЯ ПО УМОЛЧАНИЮ ИЗ CONFIG.H
// =====================================================

void SettingsManager::loadDefaults() {

    settings.tuyaAccessId = TUYA_ACCESS_ID;
    settings.tuyaAccessSecret = TUYA_ACCESS_SECRET;
    settings.tuyaServerUrl = TUYA_SERVER_URL;

    settings.mcpEndpoint = MCP_ENDPOINT;

    settings.deviceStatePollInterval =
        DEVICE_STATE_POLL_INTERVAL;

    settings.ntpServer1 = NTP_SERVER_1;
    settings.ntpServer2 = NTP_SERVER_2;
    settings.ntpServer3 = NTP_SERVER_3;

    settings.ntpSyncTimeoutAttempts =
        NTP_SYNC_TIMEOUT_ATTEMPTS;

    settings.ntpSyncDelayMs =
        NTP_SYNC_DELAY_MS;
}


// =====================================================
// ЗАГРУЗКА СОХРАНЁННЫХ ДОПОЛНИТЕЛЬНЫХ УСТРОЙСТВ
// =====================================================

void SettingsManager::loadSavedDevices() {

    savedDeviceCount = 0;

    uint8_t storedCount =
        preferences.getUChar("dev_count", 0);

    if (storedCount > MAX_SAVED_DEVICES) {
        storedCount = MAX_SAVED_DEVICES;
    }

    for (uint8_t i = 0; i < storedCount; i++) {

        String nameKey = "dev" + String(i) + "_name";
        String idKey = "dev" + String(i) + "_id";
        String propKey = "dev" + String(i) + "_prop";

        String name =
            preferences.getString(nameKey.c_str(), "");

        String deviceId =
            preferences.getString(idKey.c_str(), "");

        String propertyCode =
            preferences.getString(propKey.c_str(), "");

        if (name.isEmpty() ||
            deviceId.isEmpty() ||
            propertyCode.isEmpty()) {

            Serial.printf(
                "[Settings] Пропущено повреждённое устройство %u\n",
                i
            );

            continue;
        }

        savedDevices[savedDeviceCount].name = name;
        savedDevices[savedDeviceCount].deviceId = deviceId;
        savedDevices[savedDeviceCount].propertyCode = propertyCode;

        savedDeviceCount++;

        Serial.print("[Settings] Загружено устройство: ");
        Serial.println(name);
    }

    Serial.print("[Settings] Дополнительных устройств: ");
    Serial.println(savedDeviceCount);
}


// =====================================================
// ИНИЦИАЛИЗАЦИЯ И ЗАГРУЗКА NVS
// =====================================================

bool SettingsManager::begin() {

    loadDefaults();

    if (!preferences.begin("xiaozhi", false)) {
        Serial.println("[Settings] Ошибка открытия NVS");
        return false;
    }

    // Tuya
    settings.tuyaAccessId =
        preferences.getString(
            "tuya_id",
            settings.tuyaAccessId
        );

    settings.tuyaAccessSecret =
        preferences.getString(
            "tuya_secret",
            settings.tuyaAccessSecret
        );

    settings.tuyaServerUrl =
        preferences.getString(
            "tuya_url",
            settings.tuyaServerUrl
        );

    // MCP
    settings.mcpEndpoint =
        preferences.getString(
            "mcp_endpoint",
            settings.mcpEndpoint
        );

    // Интервал обновления устройств
    settings.deviceStatePollInterval =
        preferences.getUInt(
            "poll_ms",
            settings.deviceStatePollInterval
        );

    // NTP
    settings.ntpServer1 =
        preferences.getString(
            "ntp1",
            settings.ntpServer1
        );

    settings.ntpServer2 =
        preferences.getString(
            "ntp2",
            settings.ntpServer2
        );

    settings.ntpServer3 =
        preferences.getString(
            "ntp3",
            settings.ntpServer3
        );

    settings.ntpSyncTimeoutAttempts =
        preferences.getUShort(
            "ntp_attempts",
            settings.ntpSyncTimeoutAttempts
        );

    settings.ntpSyncDelayMs =
        preferences.getUShort(
            "ntp_delay",
            settings.ntpSyncDelayMs
        );

    // Дополнительные устройства
    loadSavedDevices();

    initialized = true;

    Serial.println("[Settings] Настройки загружены");

    return true;
}


// =====================================================
// ПОЛУЧЕНИЕ НАСТРОЕК
// =====================================================

const AppSettings& SettingsManager::get() const {
    return settings;
}


bool SettingsManager::isInitialized() const {
    return initialized;
}


// =====================================================
// ПОЛУЧЕНИЕ КОЛИЧЕСТВА СОХРАНЁННЫХ УСТРОЙСТВ
// =====================================================

uint8_t SettingsManager::getSavedDeviceCount() const {
    return savedDeviceCount;
}


// =====================================================
// ПОЛУЧЕНИЕ СОХРАНЁННОГО УСТРОЙСТВА
// =====================================================

bool SettingsManager::getSavedDevice(
    uint8_t index,
    String& name,
    String& deviceId,
    String& propertyCode
) const {

    if (index >= savedDeviceCount) {
        return false;
    }

    name = savedDevices[index].name;
    deviceId = savedDevices[index].deviceId;
    propertyCode = savedDevices[index].propertyCode;

    return true;
}


// =====================================================
// ДОБАВЛЕНИЕ И СОХРАНЕНИЕ УСТРОЙСТВА
// =====================================================

bool SettingsManager::addSavedDevice(
    const String& name,
    const String& deviceId,
    const String& propertyCode
) {

    if (!initialized) {
        Serial.println("[Settings] Менеджер не инициализирован");
        return false;
    }

    if (name.isEmpty() ||
        deviceId.isEmpty() ||
        propertyCode.isEmpty()) {

        Serial.println("[Settings] Не заполнены поля устройства");
        return false;
    }

    if (name.length() > 32 ||
        deviceId.length() > 64 ||
        propertyCode.length() > 32) {

        Serial.println("[Settings] Слишком длинные параметры устройства");
        return false;
    }

    // Проверяем заводские устройства
    for (size_t i = 0; i < TUYA_DEVICE_COUNT; i++) {

        String factoryName = TUYA_DEVICES[i].name;
        String factoryId = TUYA_DEVICES[i].deviceId;

        if (factoryName.equalsIgnoreCase(name) ||
            factoryId == deviceId) {

            Serial.println(
                "[Settings] Такое заводское устройство уже существует"
            );

            return false;
        }
    }

    // Проверяем ранее сохранённые устройства
    for (uint8_t i = 0; i < savedDeviceCount; i++) {

        if (savedDevices[i].name.equalsIgnoreCase(name) ||
            savedDevices[i].deviceId == deviceId) {

            Serial.println(
                "[Settings] Такое устройство уже существует"
            );

            return false;
        }
    }

    // Проверяем свободное место
    if (savedDeviceCount >= MAX_SAVED_DEVICES) {

        Serial.println(
            "[Settings] Достигнут лимит дополнительных устройств"
        );

        return false;
    }

    uint8_t index = savedDeviceCount;

    String nameKey = "dev" + String(index) + "_name";
    String idKey = "dev" + String(index) + "_id";
    String propKey = "dev" + String(index) + "_prop";

    // Сначала записываем параметры устройства
    bool ok = true;

    ok &= preferences.putString(
        nameKey.c_str(),
        name
    ) > 0;

    ok &= preferences.putString(
        idKey.c_str(),
        deviceId
    ) > 0;

    ok &= preferences.putString(
        propKey.c_str(),
        propertyCode
    ) > 0;

    if (!ok) {
        Serial.println("[Settings] Ошибка записи устройства в NVS");
        return false;
    }

    // Количество записываем последним
    if (preferences.putUChar(
        "dev_count",
        index + 1
    ) == 0) {

        Serial.println("[Settings] Ошибка сохранения количества устройств");
        return false;
    }

    // Обновляем оперативный список
    savedDevices[index].name = name;
    savedDevices[index].deviceId = deviceId;
    savedDevices[index].propertyCode = propertyCode;

    savedDeviceCount++;

    Serial.print("[Settings] Устройство сохранено: ");
    Serial.println(name);

    return true;
}


// =====================================================
// УДАЛЕНИЕ ДОПОЛНИТЕЛЬНОГО УСТРОЙСТВА
// =====================================================

bool SettingsManager::removeSavedDevice(
    const String& deviceId
) {

    if (!initialized) {
        Serial.println("[Settings] Менеджер не инициализирован");
        return false;
    }

    if (deviceId.isEmpty()) {
        Serial.println("[Settings] Не указан ID устройства");
        return false;
    }

    // Ищем устройство по точному ID
    int foundIndex = -1;

    for (uint8_t i = 0; i < savedDeviceCount; i++) {

        if (savedDevices[i].deviceId == deviceId) {
            foundIndex = i;
            break;
        }
    }

    if (foundIndex < 0) {
        Serial.println("[Settings] Дополнительное устройство не найдено");
        return false;
    }

    // Сохраняем старый список для возможного восстановления
    SavedDevice oldDevices[MAX_SAVED_DEVICES];
    uint8_t oldCount = savedDeviceCount;

    for (uint8_t i = 0; i < oldCount; i++) {
        oldDevices[i] = savedDevices[i];
    }

    // Формируем новый список без удаляемого устройства
    SavedDevice newDevices[MAX_SAVED_DEVICES];
    uint8_t newCount = 0;

    for (uint8_t i = 0; i < oldCount; i++) {

        if (i == foundIndex) {
            continue;
        }

        newDevices[newCount] = oldDevices[i];
        newCount++;
    }

    // Записываем новый список в NVS.
    // Счётчик пока не меняем: он обновится только после записи данных.
    bool ok = true;

    for (uint8_t i = 0; i < newCount; i++) {

        String nameKey = "dev" + String(i) + "_name";
        String idKey = "dev" + String(i) + "_id";
        String propKey = "dev" + String(i) + "_prop";

        ok &= preferences.putString(
            nameKey.c_str(),
            newDevices[i].name
        ) > 0;

        ok &= preferences.putString(
            idKey.c_str(),
            newDevices[i].deviceId
        ) > 0;

        ok &= preferences.putString(
            propKey.c_str(),
            newDevices[i].propertyCode
        ) > 0;

        if (!ok) {
            break;
        }
    }

    // Если запись нового списка не удалась,
    // пытаемся восстановить прежние данные.
    if (!ok) {

        for (uint8_t i = 0; i < oldCount; i++) {

            String nameKey = "dev" + String(i) + "_name";
            String idKey = "dev" + String(i) + "_id";
            String propKey = "dev" + String(i) + "_prop";

            preferences.putString(
                nameKey.c_str(),
                oldDevices[i].name
            );

            preferences.putString(
                idKey.c_str(),
                oldDevices[i].deviceId
            );

            preferences.putString(
                propKey.c_str(),
                oldDevices[i].propertyCode
            );
        }

        preferences.putUChar("dev_count", oldCount);

        Serial.println("[Settings] Ошибка записи нового списка устройств");
        return false;
    }

    // Обновляем количество только после записи всех данных
    if (preferences.putUChar("dev_count", newCount) == 0) {

        // Восстанавливаем прежние записи
        for (uint8_t i = 0; i < oldCount; i++) {

            String nameKey = "dev" + String(i) + "_name";
            String idKey = "dev" + String(i) + "_id";
            String propKey = "dev" + String(i) + "_prop";

            preferences.putString(
                nameKey.c_str(),
                oldDevices[i].name
            );

            preferences.putString(
                idKey.c_str(),
                oldDevices[i].deviceId
            );

            preferences.putString(
                propKey.c_str(),
                oldDevices[i].propertyCode
            );
        }

        preferences.putUChar("dev_count", oldCount);

        Serial.println("[Settings] Ошибка сохранения нового количества устройств");
        return false;
    }

    // Удаляем старые ключи последней записи.
    // Если очистка не удастся, лишние ключи не будут загружены:
    // dev_count уже содержит правильное количество.
    if (oldCount > newCount) {

        uint8_t lastIndex = oldCount - 1;

        String nameKey = "dev" + String(lastIndex) + "_name";
        String idKey = "dev" + String(lastIndex) + "_id";
        String propKey = "dev" + String(lastIndex) + "_prop";

        preferences.remove(nameKey.c_str());
        preferences.remove(idKey.c_str());
        preferences.remove(propKey.c_str());
    }

    // Обновляем оперативный список
    savedDeviceCount = newCount;

    for (uint8_t i = 0; i < newCount; i++) {
        savedDevices[i] = newDevices[i];
    }

    // Очищаем освободившуюся запись в RAM
    for (uint8_t i = newCount; i < MAX_SAVED_DEVICES; i++) {
        savedDevices[i].name = "";
        savedDevices[i].deviceId = "";
        savedDevices[i].propertyCode = "";
    }

    Serial.print("[Settings] Устройство удалено: ");
    Serial.println(deviceId);

    Serial.print("[Settings] Осталось дополнительных устройств: ");
    Serial.println(savedDeviceCount);

    return true;
}


// =====================================================
// СОХРАНЕНИЕ TUYA
// =====================================================

bool SettingsManager::saveTuya(
    const String& accessId,
    const String& accessSecret,
    const String& serverUrl
) {

    if (!initialized) return false;

    if (accessId.isEmpty() ||
        accessSecret.isEmpty() ||
        !serverUrl.startsWith("https://")) {

        Serial.println("[Settings] Некорректные настройки Tuya");
        return false;
    }

    bool ok = true;

    ok &= preferences.putString("tuya_id", accessId) > 0;
    ok &= preferences.putString("tuya_secret", accessSecret) > 0;
    ok &= preferences.putString("tuya_url", serverUrl) > 0;

    if (!ok) {
        Serial.println("[Settings] Ошибка сохранения Tuya");
        return false;
    }

    settings.tuyaAccessId = accessId;
    settings.tuyaAccessSecret = accessSecret;
    settings.tuyaServerUrl = serverUrl;

    Serial.println("[Settings] Настройки Tuya сохранены");

    return true;
}


// =====================================================
// СОХРАНЕНИЕ MCP
// =====================================================

bool SettingsManager::saveMcp(const String& endpoint) {

    if (!initialized) return false;

    if (!endpoint.startsWith("wss://") &&
        !endpoint.startsWith("ws://")) {

        Serial.println("[Settings] Некорректный MCP endpoint");
        return false;
    }

    if (preferences.putString("mcp_endpoint", endpoint) == 0) {
        Serial.println("[Settings] Ошибка сохранения MCP");
        return false;
    }

    settings.mcpEndpoint = endpoint;

    Serial.println("[Settings] Настройки MCP сохранены");

    return true;
}


// =====================================================
// СОХРАНЕНИЕ СИСТЕМНЫХ НАСТРОЕК
// =====================================================

bool SettingsManager::saveSystem(
    uint32_t pollInterval,
    const String& ntp1,
    const String& ntp2,
    const String& ntp3,
    uint16_t ntpAttempts,
    uint16_t ntpDelay
) {

    if (!initialized) return false;

    if (pollInterval < 1000 ||
        pollInterval > 60000 ||
        ntp1.isEmpty() ||
        ntp2.isEmpty() ||
        ntp3.isEmpty() ||
        ntpAttempts == 0 ||
        ntpAttempts > 120 ||
        ntpDelay < 100 ||
        ntpDelay > 5000) {

        Serial.println("[Settings] Некорректные системные настройки");
        return false;
    }

    bool ok = true;

    ok &= preferences.putUInt("poll_ms", pollInterval) > 0;

    ok &= preferences.putString("ntp1", ntp1) > 0;
    ok &= preferences.putString("ntp2", ntp2) > 0;
    ok &= preferences.putString("ntp3", ntp3) > 0;

    ok &= preferences.putUShort("ntp_attempts", ntpAttempts) > 0;
    ok &= preferences.putUShort("ntp_delay", ntpDelay) > 0;

    if (!ok) {
        Serial.println("[Settings] Ошибка сохранения системных настроек");
        return false;
    }

    settings.deviceStatePollInterval = pollInterval;

    settings.ntpServer1 = ntp1;
    settings.ntpServer2 = ntp2;
    settings.ntpServer3 = ntp3;

    settings.ntpSyncTimeoutAttempts = ntpAttempts;
    settings.ntpSyncDelayMs = ntpDelay;

    Serial.println("[Settings] Системные настройки сохранены");

    return true;
}
