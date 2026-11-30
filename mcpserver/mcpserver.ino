#include <Arduino.h>
#include <WiFi.h>
#include "WebSocketMCP.h"
#include <time.h>
#include "TuyaClient.h"
#include "config.h"
#include "devices.h"
#include "WebServerUI.h"
#include "SettingsManager.h"
#include <ESPmDNS.h>

TuyaClient tuyaClient;
SettingsManager settingsManager;
/********** НАСТРОЙКИ ***********/

#define DEBUG_SERIAL Serial

/********** ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ ***********/

WebSocketMCP mcpClient;

char inputBuffer[MAX_INPUT_LENGTH];
int inputBufferIndex = 0;
bool newCommandAvailable = false;

bool wifiConnected = false;
bool mcpConnected = false;
bool tuyaConnected = false;

// Настройки индикации Tuya
unsigned long lastTuyaBlink = 0;
bool tuyaLedState = false;

const unsigned long TUYA_BLINK_INTERVAL = 2000;
const unsigned long TUYA_BLINK_DURATION = 150;

/********** ОБЪЯВЛЕНИЕ ФУНКЦИЙ ***********/

void setupWifi();
void syncTime();

void onMcpOutput(const String &message);
void onMcpError(const String &error);
void onMcpConnectionChange(bool connected);

void processSerialCommands();
void blinkLed(int times, int delayMs);
void updateTuyaLed();

void registerMcpTools();

void printHelp();
void printStatus();

/********** СИНХРОНИЗАЦИЯ ВРЕМЕНИ ***********/

void syncTime() {
  DEBUG_SERIAL.println("[NTP] Синхронизация времени...");

  const AppSettings& settings = settingsManager.get();

  configTime(
    0,
    0,
    settings.ntpServer1.c_str(),
    settings.ntpServer2.c_str(),
    settings.ntpServer3.c_str()
  );

  time_t now = time(nullptr);
  int attempts = 0;

  while (now < 1700000000 &&
       attempts < settings.ntpSyncTimeoutAttempts) {
    delay(settings.ntpSyncDelayMs);
    now = time(nullptr);
    attempts++;

    if (attempts % 10 == 0) {
      DEBUG_SERIAL.print(".");
    }
  }

  DEBUG_SERIAL.println();

  if (now >= 1700000000) {
    DEBUG_SERIAL.println("[NTP] Время успешно синхронизировано!");
    DEBUG_SERIAL.print("[NTP] Unix timestamp: ");
    DEBUG_SERIAL.println((long)now);
  } else {
    DEBUG_SERIAL.println("[NTP] Ошибка синхронизации времени!");
    DEBUG_SERIAL.println("[NTP] Проверь доступность UDP-порта 123.");
  }
}

/********** SETUP ***********/

void setup() {
  DEBUG_SERIAL.begin(DEBUG_BAUD_RATE);
  DEBUG_SERIAL.println("\n\n[ESP32 MCP-клиент] Инициализация...");

  pinMode(STATUS_LED_PIN, OUTPUT);
  digitalWrite(STATUS_LED_PIN, LOW);

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // Инициализация менеджера настроек
  if (settingsManager.begin()) {
    DEBUG_SERIAL.println("[Settings] Менеджер настроек готов");
  } else {
    DEBUG_SERIAL.println("[Settings] Ошибка NVS! Используются настройки по умолчанию");
  }

  // Подключение к Wi-Fi
  setupWifi();
//----------------------------------------------------
//----------------------------------------------------
  if (MDNS.begin("xiaozhi-server")) {
    Serial.println();
    Serial.println("================================");
    Serial.println("Веб-сервер доступен:");
    Serial.println("http://xiaozhi-server.local");
    Serial.println("================================");
} else {
    Serial.println("Ошибка запуска mDNS");
}
//---------------------------------------------------------------------
  // Запуск веб-интерфейса
  if (WiFi.status() == WL_CONNECTED) {
    WebServerUI_begin(tuyaClient, settingsManager);
  }

  // Синхронизация времени
  if (WiFi.status() == WL_CONNECTED) {
    syncTime();
  }

  // Подключение к Tuya Cloud
  if (WiFi.status() == WL_CONNECTED) {
    DEBUG_SERIAL.println("[Tuya] Подключение к Tuya Cloud...");

    const AppSettings& settings = settingsManager.get();

    if (tuyaClient.begin(
          settings.tuyaAccessId.c_str(),
          settings.tuyaAccessSecret.c_str(),
          settings.tuyaServerUrl.c_str())) {

      DEBUG_SERIAL.println("[Tuya] Авторизация успешна!");

      tuyaConnected = true;
      lastTuyaBlink = millis();

    } else {
      DEBUG_SERIAL.print("[Tuya] Ошибка: ");
      DEBUG_SERIAL.println(tuyaClient.getLastError());

      tuyaConnected = false;
    }
  }

  // -------------------------------------------------
  // Регистрация заводских устройств из devices.h
  // -------------------------------------------------

  DEBUG_SERIAL.println("[Tuya] Регистрация основных устройств...");

  for (size_t i = 0; i < TUYA_DEVICE_COUNT; i++) {
    if (!tuyaClient.addDevice(
          TUYA_DEVICES[i].name,
          TUYA_DEVICES[i].deviceId,
          TUYA_DEVICES[i].propertyCode)) {

      DEBUG_SERIAL.print("[Tuya] Не удалось добавить устройство: ");
      DEBUG_SERIAL.println(TUYA_DEVICES[i].name);
      DEBUG_SERIAL.println(tuyaClient.getLastError());
    }
  }

  // -------------------------------------------------
  // Восстановление дополнительных устройств из NVS
  // -------------------------------------------------

  DEBUG_SERIAL.println("[Tuya] Загрузка сохранённых устройств...");

  uint8_t savedCount = settingsManager.getSavedDeviceCount();

  for (uint8_t i = 0; i < savedCount; i++) {
    String name;
    String deviceId;
    String propertyCode;

    if (settingsManager.getSavedDevice(
          i,
          name,
          deviceId,
          propertyCode)) {

      if (tuyaClient.addDevice(
            name.c_str(),
            deviceId.c_str(),
            propertyCode.c_str())) {

        DEBUG_SERIAL.print("[Tuya] Восстановлено устройство: ");
        DEBUG_SERIAL.println(name);

      } else {
        DEBUG_SERIAL.print("[Tuya] Ошибка восстановления устройства: ");
        DEBUG_SERIAL.println(name);
        DEBUG_SERIAL.println(tuyaClient.getLastError());
      }
    }
  }

  DEBUG_SERIAL.print("[Tuya] Всего устройств загружено: ");
  DEBUG_SERIAL.println(tuyaClient.getDeviceCount());

  // Инициализация MCP-клиента
  if (mcpClient.begin(
        settingsManager.get().mcpEndpoint.c_str(),
        onMcpConnectionChange)) {
    DEBUG_SERIAL.println(
      "[ESP32 MCP-клиент] Инициализация успешна, подключение к MCP-серверу..."
    );
  } else {
    DEBUG_SERIAL.println("[ESP32 MCP-клиент] Ошибка инициализации!");
  }

  // Справочная информация
  DEBUG_SERIAL.println("\nИнструкция:");
  DEBUG_SERIAL.println("- Вводите команды через последовательный монитор и нажимайте Enter");
  DEBUG_SERIAL.println("- Сообщения от MCP-сервера будут отображаться в последовательном мониторе");
  DEBUG_SERIAL.println("- Введите \"help\" для просмотра доступных команд");
  DEBUG_SERIAL.println();
}

/********** LOOP ***********/

void loop() {
  mcpClient.loop();

  WebServerUI_loop();

  processSerialCommands();

  // Индикация подключения к Tuya
  updateTuyaLed();

  // Индикация Wi-Fi и MCP
  //   if (!wifiConnected) {
  //     blinkLed(1, 100);
  //   } else if (!mcpConnected) {
  //     blinkLed(1, 500);
  //   } else {
  //     digitalWrite(STATUS_LED_PIN, HIGH);
  //   }
}

/********** WI-FI ***********/

void setupWifi() {
  DEBUG_SERIAL.print("[Wi-Fi] Подключение к ");
  DEBUG_SERIAL.println(WIFI_SSID);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);

  int attempts = 0;

  while (WiFi.status() != WL_CONNECTED && attempts < 20) {
    delay(500);
    DEBUG_SERIAL.print(".");
    attempts++;
  }

  if (WiFi.status() == WL_CONNECTED) {
    wifiConnected = true;

    DEBUG_SERIAL.println();
    DEBUG_SERIAL.println("[Wi-Fi] Подключение успешно!");

    DEBUG_SERIAL.print("[Wi-Fi] IP-адрес: ");
    DEBUG_SERIAL.println(WiFi.localIP());
  } else {
    wifiConnected = false;

    DEBUG_SERIAL.println();
    DEBUG_SERIAL.println("[Wi-Fi] Ошибка подключения! Повторные попытки будут продолжены...");
  }
}

/********** ИНДИКАЦИЯ TUYA ***********/

void updateTuyaLed() {
  unsigned long now = millis();

  // Если авторизация Tuya не прошла — светодиод выключен
  if (!tuyaConnected) {
    digitalWrite(LED_PIN, LOW);
    tuyaLedState = false;
    return;
  }

  // Включение светодиода на короткую вспышку
  if (!tuyaLedState &&
      now - lastTuyaBlink >= TUYA_BLINK_INTERVAL) {

    digitalWrite(LED_PIN, HIGH);
    tuyaLedState = true;
    lastTuyaBlink = now;
  }

  // Выключение светодиода после вспышки
  if (tuyaLedState &&
      now - lastTuyaBlink >= TUYA_BLINK_DURATION) {

    digitalWrite(LED_PIN, LOW);
    tuyaLedState = false;
  }
}

/********** MCP CALLBACKS ***********/

void onMcpOutput(const String &message) {
  DEBUG_SERIAL.print("[MCP вывод] ");
  DEBUG_SERIAL.println(message);
}

void onMcpError(const String &error) {
  DEBUG_SERIAL.print("[MCP ошибка] ");
  DEBUG_SERIAL.println(error);
}

/********** РЕГИСТРАЦИЯ MCP ИНСТРУМЕНТОВ ***********/

void registerMcpTools() {
  DEBUG_SERIAL.println("[MCP] Регистрация инструментов...");

  // -------------------------------------------------
  // 1. Системная информация ESP32
  // -------------------------------------------------

  mcpClient.registerTool(
    "system-info",
    "Получение системной информации ESP32",
    "{\"properties\":{},\"title\":\"systemInfoArguments\",\"type\":\"object\"}",
    [](const String& args) {

      DEBUG_SERIAL.println("[Получение системной информации ESP32] " + args);

      String chipModel = ESP.getChipModel();
      uint32_t chipId = ESP.getEfuseMac() & 0xFFFFFFFF;
      uint32_t flashSize = ESP.getFlashChipSize() / 1024;
      uint32_t freeHeap = ESP.getFreeHeap() / 1024;

      String resultJson =
        "{\"success\":true,\"model\":\"" + chipModel +
        "\",\"chipId\":\"" + String(chipId, HEX) +
        "\",\"flashSize\":" + String(flashSize) +
        ",\"freeHeap\":" + String(freeHeap) +
        ",\"wifiStatus\":\"" +
        (WiFi.status() == WL_CONNECTED ? "connected" : "disconnected") +
        "\",\"ipAddress\":\"" + WiFi.localIP().toString() + "\"}";

      return WebSocketMCP::ToolResponse(resultJson);
    }
  );

  DEBUG_SERIAL.println("[MCP] Инструмент системной информации зарегистрирован");

  // -------------------------------------------------
  // 2. Калькулятор
  // -------------------------------------------------

  mcpClient.registerTool(
    "calculator",
    "Простой калькулятор",
    "{\"properties\":{\"expression\":{\"title\":\"Выражение\",\"type\":\"string\"}},\"required\":[\"expression\"],\"title\":\"calculatorArguments\",\"type\":\"object\"}",
    [](const String& args) {

      DEBUG_SERIAL.println("[Простой калькулятор] " + args);

      DynamicJsonDocument doc(256);
      DeserializationError error = deserializeJson(doc, args);

      if (error) {
        return WebSocketMCP::ToolResponse(
          "{\"success\":false,\"error\":\"Неверный формат выражения\"}",
          true
        );
      }

      String expr = doc["expression"].as<String>();

      DEBUG_SERIAL.println("[Инструмент] Вычисление: " + expr);

      int result = 0;

      if (expr.indexOf("+") > 0) {
        int plusPos = expr.indexOf("+");

        int a = expr.substring(0, plusPos).toInt();
        int b = expr.substring(plusPos + 1).toInt();

        result = a + b;

      } else if (expr.indexOf("-") > 0) {
        int minusPos = expr.indexOf("-");

        int a = expr.substring(0, minusPos).toInt();
        int b = expr.substring(minusPos + 1).toInt();

        result = a - b;
      }

      String resultJson =
        "{\"success\":true,\"expression\":\"" + expr +
        "\",\"result\":" + String(result) + "}";

      return WebSocketMCP::ToolResponse(resultJson);
    }
  );

  DEBUG_SERIAL.println("[MCP] Инструмент калькулятора зарегистрирован");

  // -------------------------------------------------
  // 3. Универсальное управление устройствами Tuya
  // -------------------------------------------------

  mcpClient.registerTool(
    "tuya_switch",
    "Включение и выключение устройств Smart Life по названию",

    []() {
      DynamicJsonDocument schemaDoc(2048);

      JsonObject properties = schemaDoc.createNestedObject("properties");

      JsonObject deviceProperty = properties.createNestedObject("device");
      deviceProperty["type"] = "string";
      deviceProperty["description"] = "Название устройства";

      JsonArray deviceNames = deviceProperty.createNestedArray("enum");

      // Формируем список из всех устройств TuyaClient,
      // включая дополнительные устройства, восстановленные из NVS.
      for (uint8_t i = 0; i < tuyaClient.getDeviceCount(); i++) {
        String name;
        String deviceId;
        String propertyCode;

        if (tuyaClient.getDeviceInfo(
              i,
              name,
              deviceId,
              propertyCode)) {
          deviceNames.add(name);
        }
      }

      JsonObject stateProperty = properties.createNestedObject("state");
      stateProperty["type"] = "string";
      stateProperty["description"] = "Состояние устройства";

      JsonArray states = stateProperty.createNestedArray("enum");
      states.add("on");
      states.add("off");

      JsonArray required = schemaDoc.createNestedArray("required");
      required.add("device");
      required.add("state");

      schemaDoc["type"] = "object";

      String schema;
      serializeJson(schemaDoc, schema);

      return schema;
    }(),

    [](const String& args) {

      DEBUG_SERIAL.println("[Tuya] Команда управления: " + args);

      DynamicJsonDocument doc(512);

      DeserializationError error = deserializeJson(doc, args);

      if (error) {
        return WebSocketMCP::ToolResponse(
          "{\"success\":false,\"error\":\"Ошибка параметров\"}",
          true
        );
      }

      String device = doc["device"].as<String>();
      String state = doc["state"].as<String>();

      if (device.length() == 0 ||
          (state != "on" && state != "off")) {

        return WebSocketMCP::ToolResponse(
          "{\"success\":false,\"error\":\"Неверное устройство или состояние\"}",
          true
        );
      }

      DEBUG_SERIAL.println("[Tuya] Устройство: " + device);
      DEBUG_SERIAL.println("[Tuya] Состояние: " + state);

      bool result = tuyaClient.setDevice(
        device.c_str(),
        state == "on"
      );

      if (!result) {
        DEBUG_SERIAL.println(
          "[Tuya] Ошибка: " + tuyaClient.getLastError()
        );

        return WebSocketMCP::ToolResponse(
          "{\"success\":false,\"error\":\"Ошибка управления Tuya\"}",
          true
        );
      }

      DEBUG_SERIAL.println("[Tuya] Команда успешно выполнена!");

      String resultJson =
        "{\"success\":true,\"device\":\"" +
        device +
        "\",\"state\":\"" +
        state +
        "\"}";

      return WebSocketMCP::ToolResponse(resultJson);
    }
  );

  DEBUG_SERIAL.println("[MCP] Универсальный инструмент Tuya зарегистрирован");

  // -------------------------------------------------

  DEBUG_SERIAL.println(
    "[MCP] Регистрация завершена. Всего инструментов: " +
    String(mcpClient.getToolCount())
  );
}

/********** ИЗМЕНЕНИЕ СОСТОЯНИЯ MCP ***********/

void onMcpConnectionChange(bool connected) {
  mcpConnected = connected;

  if (connected) {
    DEBUG_SERIAL.println("[MCP] Подключение к MCP-серверу установлено");

    registerMcpTools();

  } else {
    DEBUG_SERIAL.println("[MCP] Соединение с MCP-сервером разорвано");
  }
}

/********** ОБРАБОТКА КОМАНД SERIAL ***********/

void processSerialCommands() {

  while (DEBUG_SERIAL.available() > 0) {
    char inChar = (char)DEBUG_SERIAL.read();

    if (inChar == '\n' || inChar == '\r') {

      if (inputBufferIndex > 0) {

        inputBuffer[inputBufferIndex] = '\0';

        String command = String(inputBuffer);
        command.trim();

        if (command.length() > 0) {

          if (command == "help") {
            printHelp();

          } else if (command == "status") {
            printStatus();

          } else if (command == "reconnect") {
            DEBUG_SERIAL.println("Выполняется повторное подключение...");
            mcpClient.disconnect();

          } else if (command == "tools") {
            DEBUG_SERIAL.println(
              "Количество зарегистрированных инструментов: " +
              String(mcpClient.getToolCount())
            );

          } else {

            if (mcpClient.isConnected()) {
              mcpClient.sendMessage(command);
              DEBUG_SERIAL.println("[Отправлено] " + command);

            } else {
              DEBUG_SERIAL.println(
                "Нет соединения с MCP-сервером. Отправка невозможна"
              );
            }
          }
        }

        inputBufferIndex = 0;
      }

    } else if (inChar == '\b' || inChar == 127) {

      if (inputBufferIndex > 0) {
        inputBufferIndex--;
        DEBUG_SERIAL.print("\b \b");
      }

    } else if (inputBufferIndex < MAX_INPUT_LENGTH - 1) {

      inputBuffer[inputBufferIndex++] = inChar;
      DEBUG_SERIAL.print(inChar);
    }
  }
}

/********** СПРАВКА ***********/

void printHelp() {
  DEBUG_SERIAL.println("Доступные команды:");
  DEBUG_SERIAL.println("  help      - показать эту справку");
  DEBUG_SERIAL.println("  status    - показать состояние соединения");
  DEBUG_SERIAL.println("  reconnect - переподключиться к MCP-серверу");
  DEBUG_SERIAL.println("  tools     - показать количество зарегистрированных инструментов");
  DEBUG_SERIAL.println("  Остальной текст будет отправлен непосредственно на MCP-сервер");
}

/********** СОСТОЯНИЕ СИСТЕМЫ ***********/

void printStatus() {
  DEBUG_SERIAL.println("Текущее состояние:");

  DEBUG_SERIAL.print("  Wi-Fi: ");
  DEBUG_SERIAL.println(wifiConnected ? "подключён" : "не подключён");

  if (wifiConnected) {
    DEBUG_SERIAL.print("  IP-адрес: ");
    DEBUG_SERIAL.println(WiFi.localIP());

    DEBUG_SERIAL.print("  Уровень сигнала: ");
    DEBUG_SERIAL.println(WiFi.RSSI());
  }

  DEBUG_SERIAL.print("  MCP-сервер: ");
  DEBUG_SERIAL.println(mcpConnected ? "подключён" : "не подключён");

  DEBUG_SERIAL.print("  Tuya Cloud: ");
  DEBUG_SERIAL.println(tuyaConnected ? "авторизация успешна" : "не подключён");
}

/********** МИГАНИЕ СВЕТОДИОДОМ WI-FI / MCP ***********/

void blinkLed(int times, int delayMs) {
  static int blinkCount = 0;
  static unsigned long lastBlinkTime = 0;
  static bool ledState = false;
  static int lastTimes = 0;

  if (times == 0) {
    digitalWrite(STATUS_LED_PIN, LOW);
    blinkCount = 0;
    lastTimes = 0;
    return;
  }

  if (lastTimes != times) {
    blinkCount = 0;
    lastTimes = times;
    ledState = false;
    lastBlinkTime = millis();
  }

  unsigned long now = millis();

  if (blinkCount < times * 2) {

    if (now - lastBlinkTime > delayMs) {
      lastBlinkTime = now;
      ledState = !ledState;

      digitalWrite(
        STATUS_LED_PIN,
        ledState ? HIGH : LOW
      );

      blinkCount++;
    }

  } else {
    digitalWrite(STATUS_LED_PIN, LOW);
    blinkCount = 0;
    lastTimes = 0;
  }
}