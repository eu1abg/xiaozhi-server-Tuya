#ifndef PROJECT_CONFIG_H
#define PROJECT_CONFIG_H

// =============================================================
// ВСЕ ПАРАМЕТРЫ ПРОЕКТА В ОДНОМ МЕСТЕ
// Впишите сюда свои действующие значения из прежнего mcpserver.ino
// =============================================================

// Wi-Fi
#define WIFI_SSID       "SSID"
#define WIFI_PASS       "PASS"

// Веб-панель — интервал обновления состояния устройств
#define DEVICE_STATE_POLL_INTERVAL 5000

// MCP Xiaozhi — полный WebSocket URL вместе с token
#define MCP_ENDPOINT    "your MCP_ENDPOINT"

// Tuya Cloud
#define TUYA_ACCESS_ID      "your ID TUYA"
#define TUYA_ACCESS_SECRET  "your ACCESS_SECRET TUYA"
#define TUYA_SERVER_URL     "https://openapi.tuyaeu.com"

// Serial Monitor
#define DEBUG_BAUD_RATE 115200

// Светодиоды ESP32
#define STATUS_LED_PIN 2
#define LED_PIN        2

// Буфер команд Serial
#define MAX_INPUT_LENGTH 1024

// NTP — серверы времени
#define NTP_SERVER_1 "time.google.com"
#define NTP_SERVER_2 "time.cloudflare.com"
#define NTP_SERVER_3 "pool.ntp.org"
#define NTP_SYNC_TIMEOUT_ATTEMPTS 60
#define NTP_SYNC_DELAY_MS 500

// =============================================================
// АВТОРИЗАЦИЯ ВЕБ-ПАНЕЛИ
// =============================================================

#define WEB_UI_USER "admin"
#define WEB_UI_PASSWORD "admin"

#endif // PROJECT_CONFIG_H
