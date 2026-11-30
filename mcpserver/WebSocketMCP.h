
/**
 * WebSocketMCP.h
 * Заголовочный файл библиотеки клиента WebSocket MCP для ESP32
 * Используется для подключения к MCP-серверу и двустороннего обмена данными
 */

#ifndef WEBSOCKET_MCP_H
#define WEBSOCKET_MCP_H

#include <Arduino.h>
#include <WiFi.h>
#include <WebSocketsClient.h>
#include <ArduinoJson.h>  // Библиотека для разбора JSON
#include <vector>
#include <functional>

/**
 * Класс WebSocketMCP
 * Обеспечивает подключение к MCP-серверу через WebSocket и обмен данными
 */
class WebSocketMCP {
public:
  // Структура содержимого ответа инструмента
  // Пример отправки в WebSocket:
  // {"jsonrpc":"2.0","id":48,"result":{"content":[{"type":"text","text":"{\n  \"success\": true,\n  \"result\": 2\n}"}],"isError":false}}
  struct ToolContentItem {
    String type;  // Тип содержимого, например "text"
    String text;  // Текстовое содержимое
  };
  
  // Структура ответа инструмента
  struct ToolResponse {
    std::vector<ToolContentItem> content;  // Массив содержимого ответа
    bool isError;                          // Признак того, что ответ содержит ошибку
    
    // Конструктор: создаёт ответ из одного текстового значения
    ToolResponse(const String& textContent, bool error = false) {
      ToolContentItem item;
      item.type = "text";
      
      // Пытаемся определить, является ли текст JSON, и отформатировать его
      // Проверяем наличие открывающей { и закрывающей } скобок
      String trimmedText = textContent;
      trimmedText.trim();
      
      if (trimmedText.startsWith("{") && trimmedText.endsWith("}")) {
        // Используем метод formatJsonString класса WebSocketMCP для форматирования
        // Поскольку это статический метод, создаём временный экземпляр для вызова нестатического метода
        WebSocketMCP* instance = WebSocketMCP::instance;
        if (instance) {
          item.text = instance->formatJsonString(textContent);
        } else {
          item.text = textContent;
        }
      } else {
        item.text = textContent;
      }
      
      content.push_back(item);
      isError = error;
    }

    // Дополнительный конструктор для обработки параметров типов bool и String
    ToolResponse(bool error, const String& message) {
      ToolContentItem item;
      item.type = "text";
      item.text = message;
      content.push_back(item);
      isError = error;
    }
    
    // Конструктор по умолчанию
    ToolResponse() : isError(false) {}
    
    // Создание ответа из JSON-объекта (вспомогательный метод)
    static ToolResponse fromJson(const JsonObject& json, bool error = false) {
      String jsonStr;
      serializeJson(json, jsonStr);
      return ToolResponse(jsonStr, error);
    }
  };

  // Вспомогательный класс для обработки параметров
  class ToolParams {
  public:
    ToolParams(const String& json) {
      DeserializationError error = deserializeJson(doc, json);
      valid = !error;
    }

    // Статический метод создания объекта из JsonVariantConst
    // Создаёт новый объект ToolParams, сериализуя переданное значение и повторно разбирая его
    // Полезен для надёжной обработки элементов JsonArray и вложенных JsonObject
    static ToolParams fromVariant(const JsonVariantConst& variant) {
      String variantJson;
      serializeJson(variant, variantJson);
      return ToolParams(variantJson);
    }
    
    template<typename T>
    T get(const String& key, T defaultValue) const {
      if (!valid || !doc.is<JsonObject>() || !doc.as<JsonObjectConst>().containsKey(key)) {
        return defaultValue;
      }
      return doc.as<JsonObjectConst>()[key].as<T>();
    }
    
    JsonVariantConst getJsonValue(const String& key) const {
      if (!valid || !doc.is<JsonObject>() || !doc.as<JsonObjectConst>().containsKey(key)) {
        return JsonVariantConst();
      }
      return doc.as<JsonObjectConst>()[key];
    }
    
    JsonArrayConst getJsonArray(const String& key) const {
      if (!valid || !doc.is<JsonObject>() || !doc.as<JsonObjectConst>().containsKey(key) || !doc.as<JsonObjectConst>()[key].is<JsonArray>()) {
        return JsonArrayConst();
      }
      return doc.as<JsonObjectConst>()[key].as<JsonArrayConst>();
    }
    
    bool isArray(const String& key) const {
      if (!valid || !doc.is<JsonObject>() || !doc.as<JsonObjectConst>().containsKey(key)) {
        return false;
      }
      return doc.as<JsonObjectConst>()[key].is<JsonArray>();
    }
    
    size_t getArraySize(const String& key) const {
      if (!valid || !doc.is<JsonObject>() || !doc.as<JsonObjectConst>().containsKey(key) || !doc.as<JsonObjectConst>()[key].is<JsonArray>()) {
        return 0;
      }
      return doc.as<JsonObjectConst>()[key].as<JsonArrayConst>().size();
    }

    // Проверяет, является ли корневой элемент документа ToolParams JSON-объектом
    bool isJsonObject() const {
      return valid && doc.is<JsonObject>();
    }

    // Проверяет, является ли корневой элемент документа ToolParams JSON-массивом
    bool isJsonArray() const {
      return valid && doc.is<JsonArray>();
    }

    // Возвращает корневой элемент как JsonObjectConst, если он является объектом
    JsonObjectConst getAsJsonObject() const {
      if (isJsonObject()) {
        return doc.as<JsonObjectConst>();
      }
      return JsonObjectConst(); // Возвращает пустой JsonObjectConst
    }

    // Возвращает корневой элемент как JsonArrayConst, если он является массивом
    JsonArrayConst getAsJsonArray() const {
      if (isJsonArray()) {
        return doc.as<JsonArrayConst>();
      }
      return JsonArrayConst(); // Возвращает пустой JsonArrayConst
    }
    
    bool contains(const String& key) const {
      return valid && doc.is<JsonObject>() && doc.as<JsonObjectConst>().containsKey(key);
    }
    
    String getDebugJson() const {
      String result;
      if (valid) {
        serializeJson(doc, result);
      } else {
        result = "{\"error\":\"Invalid JSON document in ToolParams\"}";
      }
      return result;
    }
    
    bool isValid() const {
      return valid;
    }
    
  private:
    DynamicJsonDocument doc{2048}; // Размер документа JSON
    bool valid = false;
  };

  // Определение типа функции обратного вызова инструмента
  // Принимает строку с параметрами JSON и возвращает структуру ToolResponse
  typedef std::function<ToolResponse(const String&)> ToolCallback; // Изменённый тип: принимает ToolParams&

  // Определение типов функций обратного вызова
  // Функция вывода: void(const String&)
  typedef void (*OutputCallback)(const String&);
  // Функция обработки ошибок: void(const String&)
  typedef void (*ErrorCallback)(const String&);
  // Функция уведомления об изменении состояния соединения: void(bool)
  typedef void (*ConnectionCallback)(bool);

  WebSocketMCP();

  /**
   * Инициализация соединения WebSocket
   * @param mcpEndpoint Адрес WebSocket-сервера (ws://host:port/path)
   * @param outputCb Функция обратного вызова для вывода данных (аналог stdout)
   * @param errorCb Функция обратного вызова для сообщений об ошибках (аналог stderr)
   * @param connCb Функция обратного вызова при изменении состояния соединения
   * @return Успешность инициализации
   *
   * Примечание: при подключении используются следующие настройки тайм-аутов:
   * - PING_INTERVAL: интервал отправки контрольного ping, по умолчанию 45 секунд
   * - DISCONNECT_TIMEOUT: время ожидания перед отключением, по умолчанию 60 секунд
   * - INITIAL_BACKOFF: начальное время ожидания перед повторным подключением, по умолчанию 1 секунда
   * - MAX_BACKOFF: максимальное время ожидания перед повторным подключением, по умолчанию 60 секунд
   */
  bool begin(const char *mcpEndpoint, ConnectionCallback connCb = nullptr);

  /**
   * Отправка данных на WebSocket-сервер (аналог stdin)
   * @param message Отправляемое сообщение
   * @return Успешность отправки
   */
  bool sendMessage(const String &message);

  /**
   * Обработка событий WebSocket и поддержание соединения
   * Необходимо часто вызывать в основном цикле программы
   */
  void loop();

  /**
   * Проверка наличия подключения к серверу
   * @return Состояние соединения
   */
  bool isConnected();

  /**
   * Разрыв соединения
   */
  void disconnect();

  /**
   * Настройка уровня журналирования и функций обратного вызова
   * @param level Уровень журналирования
   * @param logCb Функция обратного вызова для журнала
   */

  // Методы регистрации и управления инструментами
  bool registerTool(const String &name, const String &description, const String &inputSchema, ToolCallback callback);
  // Упрощённый интерфейс регистрации инструмента
  bool registerSimpleTool(const String &name, const String &description, 
                         const String &paramName, const String &paramDesc, 
                         const String &paramType, ToolCallback callback);
  
  bool unregisterTool(const String &name);
  size_t getToolCount();
  void clearTools();

private:
  WebSocketsClient webSocket;
  ConnectionCallback connectionCallback;

  bool connected;
  unsigned long lastReconnectAttempt;

  // Настройки повторного подключения
  static const int INITIAL_BACKOFF = 1000; // Начальное время ожидания (миллисекунды)
  static const int MAX_BACKOFF = 60000;    // Максимальное время ожидания (миллисекунды)
  static const int PING_INTERVAL = 10000;  // Интервал ping (миллисекунды)
  static const int DISCONNECT_TIMEOUT = 60000; // Тайм-аут отключения (миллисекунды)
  int currentBackoff;
  int reconnectAttempt;

  // Обработчик событий WebSocket
  static void webSocketEvent(WStype_t type, uint8_t *payload, size_t length);
  static WebSocketMCP *instance;

  // Обработка повторного подключения
  void handleReconnect();
  void resetReconnectParams();

  // Дополнительные переменные и методы
  unsigned long lastPingTime = 0;
  void handleJsonRpcMessage(const String &message);

  // Описание структуры инструмента
  struct Tool {
    String name;           // Название инструмента
    String description;    // Описание инструмента
    String inputSchema;    // Схема входных данных инструмента (в формате JSON)
    ToolCallback callback; // Функция обратного вызова при вызове инструмента
  };

  // Список зарегистрированных инструментов
  std::vector<Tool> _tools;

  // Вспомогательные методы
  String escapeJsonString(const String &input);
  
  // Форматирование JSON-строки: каждая пара ключ-значение размещается на отдельной строке
  String formatJsonString(const String &jsonStr);
};

#endif // WEBSOCKET_MCP_H
