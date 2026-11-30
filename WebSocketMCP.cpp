/**
 * WebSocketMCP.cpp
 * Реализация библиотеки клиента WebSocket MCP для ESP32
 * Используется для подключения к MCP-серверу и двустороннего обмена данными
 */

#include "WebSocketMCP.h"

// Инициализация указателя на статический экземпляр
WebSocketMCP* WebSocketMCP::instance = nullptr;

// Определение статических констант
const int WebSocketMCP::INITIAL_BACKOFF;
const int WebSocketMCP::MAX_BACKOFF;
const int WebSocketMCP::PING_INTERVAL;
const int WebSocketMCP::DISCONNECT_TIMEOUT;

WebSocketMCP::WebSocketMCP() : connected(false), lastReconnectAttempt(0), 
                              currentBackoff(INITIAL_BACKOFF), reconnectAttempt(0) {
  // Устанавливаем указатель на статический экземпляр
  instance = this;
  connectionCallback = nullptr;
}

bool WebSocketMCP::begin(const char *mcpEndpoint,  ConnectionCallback connCb) {
  // Сохраняем функцию обратного вызова
  connectionCallback = connCb;
  
  // Разбираем URL WebSocket
  String url = String(mcpEndpoint);
  int protocolPos = url.indexOf("://");
  String protocol = url.substring(0, protocolPos);
  
  String remaining = url.substring(protocolPos + 3);
  int pathPos = remaining.indexOf('/');
  
  String host;
  String path = "/";
  int port = 80;
  
  if (pathPos >= 0) {
    host = remaining.substring(0, pathPos);
    path = remaining.substring(pathPos);
  } else {
    host = remaining;
  }
  
  // Проверяем порт
  int portPos = host.indexOf(':');
  if (portPos >= 0) {
    port = host.substring(portPos + 1).toInt();
    host = host.substring(0, portPos);
  } else {
    // Устанавливаем порт по умолчанию в зависимости от протокола
    if (protocol == "ws") {
      port = 80;
    } else if (protocol == "wss") {
      port = 443;
    }
  }
  
  // Настраиваем клиент WebSocket
  if (protocol == "wss") {
    webSocket.beginSSL(host.c_str(), port, path.c_str());
  } else {
    webSocket.begin(host.c_str(), port, path.c_str());
  }
  
  // Устанавливаем тайм-аут отключения на 60 секунд
  // webSocket.setReconnectInterval(DISCONNECT_TIMEOUT);
  webSocket.enableHeartbeat(PING_INTERVAL, PING_INTERVAL, DISCONNECT_TIMEOUT);
  
  // Регистрируем обработчик событий
  webSocket.onEvent(webSocketEvent);
  
  Serial.println("[WebSocketMCP] Подключение к серверу WebSocket: " + url);
  return true;
}

void WebSocketMCP::webSocketEvent(WStype_t type, uint8_t *payload, size_t length) {
  // Проверяем наличие экземпляра
  if (!instance) {
    return;
  }
  
  switch (type) {
    case WStype_DISCONNECTED:
      if (instance->connected) {
        instance->connected = false;
        Serial.println("[WebSocketMCP] Соединение WebSocket разорвано");
        if (instance->connectionCallback) {
          instance->connectionCallback(false);
        }
      }
      break;
      
    case WStype_CONNECTED:
      {
        instance->connected = true;
        instance->resetReconnectParams();
        Serial.println("[WebSocketMCP] WebSocket подключён");
        if (instance->connectionCallback) {
          instance->connectionCallback(true);
        }
      }
      break;
      
    case WStype_TEXT:
      {
        // Получено сообщение WebSocket, обрабатываем запрос JSON-RPC
        String message = String((char *)payload);
        instance->handleJsonRpcMessage(message);
      }
      break;
      
    case WStype_BIN:
      Serial.println("[WebSocketMCP] Получены бинарные данные, длина: " + String(length));
      break;
      
    case WStype_ERROR:
    case WStype_FRAGMENT_TEXT_START:
    case WStype_FRAGMENT_BIN_START:
    case WStype_FRAGMENT:
    case WStype_FRAGMENT_FIN:
      break;
  }
}

bool WebSocketMCP::sendMessage(const String &message) {
  if (!connected) {
    Serial.println("[WebSocketMCP] Нет подключения к серверу WebSocket, невозможно отправить сообщение");
    return false;
  }
  // Отправляем текстовое сообщение на сервер WebSocket (аналог stdin)
  Serial.println("[WebSocketMCP] Отправка сообщения: " + message);
  String msg = message;
  webSocket.sendTXT(msg);
  return true;
}

void WebSocketMCP::loop() {
  // Обрабатываем соединение WebSocket
  webSocket.loop();
  
  // Проверяем, требуется ли повторное подключение
  if (!connected) {
    handleReconnect();
  }
  
  // Проверяем возможное превышение времени ожидания ping
  if (connected && lastPingTime > 0) {
    unsigned long now = millis();
    // Если ping не поступал более 2 минут, возможно, соединение потеряно
    if (now - lastPingTime > 120000) {
      Serial.println("[WebSocketMCP] Тайм-аут Ping, перезапуск соединения");
      disconnect();
    }
  }
}

bool WebSocketMCP::isConnected() {
  return connected;
}

void WebSocketMCP::disconnect() {
  if (connected) {
    webSocket.disconnect();
    connected = false;
    lastPingTime = 0;
  }
}

void WebSocketMCP::handleReconnect() {
  // Библиотека WebSocket уже имеет функцию автоматического переподключения.
  // Здесь в основном обрабатываются состояние переподключения, журнал и уведомления.
  unsigned long now = millis();
  if (!connected && (now - lastReconnectAttempt > currentBackoff || lastReconnectAttempt == 0)) {
    reconnectAttempt++;
    lastReconnectAttempt = now;
    
    // Вычисляем время ожидания следующей попытки подключения (экспоненциальная задержка)
    currentBackoff = min(currentBackoff * 2, MAX_BACKOFF);
    
    Serial.println("[WebSocketMCP] Попытка повторного подключения (номер попытки: " + String(reconnectAttempt) + 
        ", ожидание до следующей попытки: " + String(currentBackoff / 1000.0, 2) + " сек.)");
  }
}

void WebSocketMCP::resetReconnectParams() {
  reconnectAttempt = 0;
  currentBackoff = INITIAL_BACKOFF;
  lastReconnectAttempt = 0;
}

// Метод обработки сообщений JSON-RPC
void WebSocketMCP::handleJsonRpcMessage(const String &message) {
  DynamicJsonDocument doc(1024);
  DeserializationError error = deserializeJson(doc, message);
  
  if (error) {
    Serial.println("[WebSocketMCP] Ошибка разбора JSON: " + String(error.c_str()));
    return;
  }
  
  // Проверяем, является ли сообщение запросом ping
  if (doc.containsKey("method") && doc["method"] == "ping") {
    // Запоминаем время последнего полученного ping
    lastPingTime = millis();
    
    // Формируем ответ pong — используем исходный id без изменений
    String id = doc["id"].as<String>();
    Serial.println("[WebSocketMCP] Получен запрос ping: " + id);

    String response = "{\"jsonrpc\":\"2.0\",\"id\":" + id + ",\"result\":{}}";
    sendMessage(response);

    Serial.println("[WebSocketMCP] Отправлен ответ на ping: " + id);
  }
  // Обрабатываем запрос инициализации
  else if (doc.containsKey("method") && doc["method"] == "initialize") {
    String id = doc["id"].as<String>();
    
    String serverName = "ESP-HA"; 

    // Отправляем ответ на запрос инициализации
    String response = "{\"jsonrpc\":\"2.0\",\"id\":" + id + 
      ",\"result\":{\"protocolVersion\":\"2024-11-05\",\"capabilities\":{\"experimental\":{},\"prompts\":{\"listChanged\":false},\"resources\":{\"subscribe\":false,\"listChanged\":false},\"tools\":{\"listChanged\":false}},\"serverInfo\":{\"name\":\"" + serverName + "\",\"version\":\"1.0.0\"}}}";
    
    sendMessage(response);
    Serial.println("[WebSocketMCP] Отправлен ответ на запрос initialize");
    
    // Отправляем уведомление об успешной инициализации
    sendMessage("{\"jsonrpc\":\"2.0\",\"method\":\"notifications/initialized\"}");
  }
  // Обрабатываем запрос tools/list для получения списка инструментов
  else if (doc.containsKey("method") && doc["method"] == "tools/list") {
    String id = doc["id"].as<String>();
    
    // Здесь можно настроить список инструментов в соответствии с реальными потребностями
    String response = "{\"jsonrpc\":\"2.0\",\"id\":" + id + 
      ",\"result\":{\"tools\":[";
    
    // Формируем информацию об инструментах из зарегистрированного списка
    if (_tools.size() > 0) {
      for (size_t i = 0; i < _tools.size(); i++) {
        if (i > 0) {
          response += ",";
        }
        response += "{\"name\":\"" + _tools[i].name + "\",";
        response += "\"description\":\"" + _tools[i].description + "\",";
        response += "\"inputSchema\":" + _tools[i].inputSchema + "}";
      }
    }
    
    response += "]}}";
    
    sendMessage(response);
    Serial.println("[WebSocketMCP] Отправлен список инструментов. Количество: " + String(_tools.size()));
  }
  // Обрабатываем запрос tools/call для вызова инструмента
  else if (doc.containsKey("method") && doc["method"] == "tools/call") {
    int id = doc["id"].as<int>();
    String toolName = doc["params"]["name"].as<String>();
    JsonObject arguments = doc["params"]["arguments"].as<JsonObject>();
    
    Serial.println("[WebSocketMCP] Получен запрос на вызов инструмента: " + toolName);
    
    // Ищем инструмент в зарегистрированном списке
    bool toolFound = false;
    ToolResponse toolResponse;
    
    for (size_t i = 0; i < _tools.size(); i++) {
      if (_tools[i].name == toolName) {
        toolFound = true;
        // Вызываем функцию обратного вызова инструмента, передаём ей параметры и получаем результат
        if (_tools[i].callback) {
          String argumentsJson;
          serializeJson(arguments, argumentsJson);
          
          // Вызываем функцию и получаем структурированный результат
          toolResponse = _tools[i].callback(argumentsJson);
        } else {
          toolResponse = ToolResponse("{\"error\":\"Tool callback not registered\"}", true);
        }
        break;
      }
    }
    
    if (!toolFound) {
      toolResponse = ToolResponse("{\"error\":\"Tool not found: " + toolName + "\"}", true);
    }
    
    // Формируем ответ
    DynamicJsonDocument responseDoc(2048);
    responseDoc["jsonrpc"] = "2.0";
    responseDoc["id"] = id;
    
    JsonObject result = responseDoc.createNestedObject("result");
    
    JsonArray content = result.createNestedArray("content");
    for (const auto& item : toolResponse.content) {
      JsonObject contentItem = content.createNestedObject();
      contentItem["type"] = item.type;
      contentItem["text"] = item.text;
    }

    result["isError"] = toolResponse.isError;
    
    String response;
    serializeJson(responseDoc, response);
    
    sendMessage(response);
    Serial.println("[WebSocketMCP] Вызов инструмента завершён: " + toolName + (toolResponse.isError ? " (ошибка)" : ""));
  }
}

// Экранирование специальных символов в JSON-строке
String WebSocketMCP::escapeJsonString(const String &input) {
  String result = "";
  for (size_t i = 0; i < input.length(); i++) {
    char c = input[i];
    if (c == '\"' || c == '\\' || c == '/' || 
        c == '\b' || c == '\f' || c == '\n' || 
        c == '\r' || c == '\t') {
      if (c == '\"') result += "\\\"";
      else if (c == '\\') result += "\\\\";
      else if (c == '/') result += "\\/";
      else if (c == '\b') result += "\\b";
      else if (c == '\f') result += "\\f";
      else if (c == '\n') result += "\\n";
      else if (c == '\r') result += "\\r";
      else if (c == '\t') result += "\\t";
    } else {
      result += c;
    }
  }
  return result;
}

// Метод регистрации инструмента с функцией обратного вызова
bool WebSocketMCP::registerTool(const String &name, const String &description, 
                              const String &inputSchema, ToolCallback callback) {
  // Проверяем, существует ли уже такой инструмент
  for (size_t i = 0; i < _tools.size(); i++) {
    if (_tools[i].name == name) {
      // Если инструмент существует, обновляем его функцию обратного вызова
      _tools[i].callback = callback;
      Serial.println("[WebSocketMCP] Обновлена функция обратного вызова инструмента: " + name);
      return true;
    }
  }
  
  // Создаём новый инструмент и добавляем его в список
  Tool newTool;
  newTool.name = name;
  newTool.description = description;
  newTool.inputSchema = inputSchema;
  newTool.callback = callback;
  
  _tools.push_back(newTool);
  Serial.println("[WebSocketMCP] Успешно зарегистрирован инструмент: " + name);
  return true;
}

// Упрощённый метод регистрации инструмента
bool WebSocketMCP::registerSimpleTool(const String &name, const String &description, 
                                    const String &paramName, const String &paramDesc, 
                                    const String &paramType, ToolCallback callback) {
  // Формируем простую схему inputSchema
  String inputSchema = "{\"type\":\"object\",\"properties\":{\"" + 
                      paramName + "\":{\"type\":\"" + paramType + 
                      "\",\"description\":\"" + paramDesc + 
                      "\"}},\"required\":[\"" + paramName + "\"]}";
                      
  return registerTool(name, description, inputSchema, callback);
}

// Удаление зарегистрированного инструмента
bool WebSocketMCP::unregisterTool(const String &name) {
  for (size_t i = 0; i < _tools.size(); i++) {
    if (_tools[i].name == name) {
      _tools.erase(_tools.begin() + i);
      Serial.println("[WebSocketMCP] Инструмент удалён: " + name);
      return true;
    }
  }
  Serial.println("[WebSocketMCP] Инструмент " + name + " не существует, удаление невозможно");
  return false;
}

// Получение количества зарегистрированных инструментов
size_t WebSocketMCP::getToolCount() {
  return _tools.size();
}

// Очистка списка всех инструментов
void WebSocketMCP::clearTools() {
  _tools.clear();
  Serial.println("[WebSocketMCP] Все инструменты удалены");
}

// Форматирование JSON-строки: каждая пара ключ-значение размещается на отдельной строке
String WebSocketMCP::formatJsonString(const String &jsonStr) {
  // 1. Проверяем, не является ли строка пустой или некорректной
  if (jsonStr.length() == 0) {
    return "{}";
  }

  // 2. Пытаемся разобрать JSON, чтобы убедиться в его корректности
  DynamicJsonDocument doc(1024);
  DeserializationError error = deserializeJson(doc, jsonStr);
  
  if (error) {
    // Если разбор завершился ошибкой, возвращаем исходную строку
    return jsonStr;
  }
  
  // 3. Инициализируем результирующую строку
  String result = "{\n";
  
  // 4. Получаем все ключи JSON-объекта
  JsonObject obj = doc.as<JsonObject>();
  bool firstItem = true;
  
  // 5. Перебираем все пары ключ-значение JSON-объекта
  for (JsonPair p : obj) {
    if (!firstItem) {
      result += ",\n";
    }
    firstItem = false;
    
    // Добавляем отступ в два пробела
    result += "  \"" + String(p.key().c_str()) + "\": ";
    
    // Формируем представление значения в зависимости от его типа
    if (p.value().is<JsonObject>() || p.value().is<JsonArray>()) {
      // Если значение является объектом или массивом, используем serializeJson
      String nestedJson;
      serializeJson(p.value(), nestedJson);
      result += nestedJson;
    } else if (p.value().is<const char*>() || p.value().is<String>()) {
      // Если значение является строкой, добавляем кавычки
      result += "\"" + String(p.value().as<const char*>()) + "\"";
    } else {
      // Для остальных типов данных (числа, логические значения и т. д.)
      String valueStr;
      serializeJson(p.value(), valueStr);
      result += valueStr;
    }
  }
  
  // 6. Добавляем закрывающую скобку (перенос строки и закрытие объекта)
  result += "\n}";
  
  return result;
}
