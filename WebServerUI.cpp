#include "WebServerUI.h"
#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "config.h"

// Преобразование значения макроса в строку
#define CONFIG_STRINGIFY_INNER(x) #x
#define CONFIG_STRINGIFY(x) CONFIG_STRINGIFY_INNER(x)

// =============================================================
// НАСТРОЙКИ
// =============================================================

static WebServer server(80);

static TuyaClient* webTuya = nullptr;
static SettingsManager* webSettings = nullptr;
static DeviceListChangedCallback deviceListChangedCallback = nullptr;
// =============================================================
// АВТОРИЗАЦИЯ
// =============================================================

static bool checkAuth() {
    if (server.authenticate(WEB_UI_USER, WEB_UI_PASSWORD)) {
        return true;
    }

    server.requestAuthentication();
    return false;
}

// =============================================================
// HTML ИНТЕРФЕЙС
// =============================================================

static const char PAGE[] PROGMEM = R"UIHTML(
<!DOCTYPE html>
<html lang="ru">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Xiaozhi · Tuya Server</title>

<style>
:root {
    --bg: #0b1020;
    --panel: #121a2d;
    --panel2: #182238;
    --border: #26334d;
    --text: #e8eefc;
    --muted: #8d9bb5;
    --blue: #5794ff;
    --green: #28c98b;
    --red: #ff6577;
}

* { box-sizing: border-box; }

body {
    margin: 0;
    background: var(--bg);
    color: var(--text);
    font-family: Arial, sans-serif;
}

header {
    padding: 20px 24px;
    background: #10182a;
    border-bottom: 1px solid var(--border);
    display: flex;
    align-items: center;
    justify-content: space-between;
    flex-wrap: wrap;
    gap: 12px;
}

.logo {
    font-size: 21px;
    font-weight: bold;
}

.logo span { color: var(--blue); }

.connection {
    color: var(--green);
    font-size: 13px;
}

nav {
    display: flex;
    gap: 8px;
    padding: 14px 20px;
    border-bottom: 1px solid var(--border);
    overflow-x: auto;
}

nav button {
    background: transparent;
    border: 1px solid transparent;
    color: var(--muted);
    padding: 10px 15px;
    border-radius: 9px;
    cursor: pointer;
    white-space: nowrap;
    font-size: 14px;
}

nav button.active {
    background: #1b2b49;
    border-color: #31558d;
    color: white;
}

main {
    max-width: 1150px;
    margin: auto;
    padding: 24px;
}

.tab { display: none; }
.tab.active { display: block; }

h2 {
    margin-top: 0;
    font-size: 22px;
}

.subtitle {
    color: var(--muted);
    font-size: 14px;
    margin-top: -8px;
    margin-bottom: 22px;
}

.grid {
    display: grid;
    grid-template-columns: repeat(auto-fit, minmax(230px, 1fr));
    gap: 16px;
}

.card, .device-card {
    background: var(--panel);
    border: 1px solid var(--border);
    border-radius: 14px;
    padding: 19px;
}

.card-title {
    color: var(--muted);
    font-size: 13px;
    margin-bottom: 12px;
}

.card-value {
    font-size: 25px;
    font-weight: bold;
}

.device-name {
    font-size: 17px;
    font-weight: bold;
    margin-bottom: 12px;
}

.device-id {
    color: var(--muted);
    font-size: 11px;
    overflow-wrap: anywhere;
    margin-bottom: 7px;
}

.device-code {
    color: var(--blue);
    font-size: 12px;
    margin-bottom: 17px;
}

.device-footer {
    display: flex;
    gap: 8px;
    flex-wrap: wrap;
}

.btn {
    border: 0;
    border-radius: 8px;
    padding: 10px 14px;
    cursor: pointer;
    font-size: 13px;
    font-weight: bold;
}

.btn:disabled {
    opacity: 0.5;
    cursor: wait;
}

.btn.primary {
    background: var(--blue);
    color: white;
}

.btn.green {
    background: #176e55;
    color: white;
}

.btn.red {
    background: #713343;
    color: white;
}

.btn.selected-on {
    background: #20c987;
    color: #061b13;
    box-shadow: 0 0 0 2px rgba(32, 201, 135, 0.3);
}

.btn.selected-off {
    background: #e65368;
    color: white;
    box-shadow: 0 0 0 2px rgba(230, 83, 104, 0.3);
}

.btn.ghost {
    background: var(--panel2);
    color: var(--text);
    border: 1px solid var(--border);
}

.status {
    display: inline-block;
    padding: 6px 10px;
    border-radius: 7px;
    background: #173c34;
    color: var(--green);
    font-size: 12px;
    margin-bottom: 12px;
}

.status.offline {
    background: #382b35;
    color: #ff9aa7;
}

.status.unknown {
    background: #343344;
    color: #c0badb;
}

.info {
    color: var(--muted);
    line-height: 1.6;
    font-size: 14px;
}

.log-box {
    background: #080d18;
    border: 1px solid var(--border);
    border-radius: 12px;
    padding: 15px;
    min-height: 220px;
    max-height: 400px;
    overflow-y: auto;
    font-family: monospace;
    font-size: 12px;
}

.log-entry {
    padding: 7px 0;
    border-bottom: 1px solid #1b263b;
    overflow-wrap: anywhere;
}

.log-time { color: var(--muted); }
.log-source { color: var(--blue); margin: 0 7px; }
.log-error { color: var(--red); }

.empty {
    color: var(--muted);
    padding: 25px;
    text-align: center;
    border: 1px dashed var(--border);
    border-radius: 12px;
}

.form-group {
    margin-bottom: 16px;
}

.form-group label {
    display: block;
    color: var(--muted);
    font-size: 13px;
    margin-bottom: 7px;
}

.form-group input {
    width: 100%;
    padding: 12px;
    border: 1px solid var(--border);
    border-radius: 8px;
    background: #080d18;
    color: var(--text);
    font-size: 14px;
    outline: none;
}

.form-group input:focus {
    border-color: var(--blue);
}

/* Поле с кнопкой показать/скрыть секрет */
.password-wrap {
    position: relative;
    width: 100%;
}

.password-wrap input {
    padding-right: 48px;
}

.password-toggle {
    position: absolute;
    top: 50%;
    right: 8px;
    transform: translateY(-50%);
    width: 34px;
    height: 34px;
    display: flex;
    align-items: center;
    justify-content: center;
    border: 0;
    border-radius: 7px;
    background: transparent;
    color: var(--muted);
    cursor: pointer;
}

.password-toggle:hover {
    color: var(--text);
    background: var(--panel2);
}

.password-toggle svg {
    width: 19px;
    height: 19px;
    fill: none;
    stroke: currentColor;
    stroke-width: 1.8;
    stroke-linecap: round;
    stroke-linejoin: round;
}

.settings-section {
    margin-bottom: 18px;
}

.settings-section h3 {
    font-size: 16px;
    margin-top: 0;
    margin-bottom: 18px;
}

.message {
    margin-top: 12px;
    font-size: 13px;
    color: var(--green);
    min-height: 18px;
}

.message.error {
    color: var(--red);
}

footer {
    color: var(--muted);
    text-align: center;
    padding: 25px;
    font-size: 12px;
}

@media(max-width:600px) {
    main { padding: 16px; }
    header { padding: 17px; }
}
</style>
</head>

<body>

<header>
    <div class="logo">Xiaozhi <span>·</span> Tuya Server</div>
    <div class="connection">● Сервер ESP32 активен</div>
</header>

<nav>
    <button class="active" onclick="showTab('overview', this)">Обзор</button>
    <button onclick="showTab('devices', this)">Устройства</button>
    <button onclick="showTab('settings', this)">Настройки</button>
    <button onclick="showTab('system', this)">Система</button>
    <button onclick="showTab('logs', this)">Журнал</button>
</nav>

<main>

<section id="overview" class="tab active">

    <h2>Обзор сервера</h2>
    <div class="subtitle">Состояние системы Xiaozhi · Tuya</div>

    <div class="grid">

        <div class="card">
            <div class="card-title">Статус сервера</div>
            <div class="card-value" style="color:var(--green)">ONLINE</div>
        </div>

        <div class="card">
            <div class="card-title">Зарегистрировано устройств</div>
            <div class="card-value" id="deviceCount">0</div>
        </div>

        <div class="card">
            <div class="card-title">Управление</div>
            <div class="card-value" style="color:var(--blue)">Tuya API</div>
        </div>

    </div>

    <div class="card" style="margin-top:18px">
        <div class="card-title">Информация</div>
        <p class="info">
            Веб-интерфейс позволяет просматривать список устройств,
            получать их реальные состояния и отправлять команды
            включения и выключения через Tuya Cloud.
        </p>
    </div>

</section>

<section id="devices" class="tab">

    <h2>Устройства</h2>

    <div class="subtitle">
        Список устройств и их реальные состояния из Tuya Cloud
    </div>

    <div style="margin-bottom:18px;display:flex;align-items:center;gap:12px;flex-wrap:wrap">
        <button class="btn primary" onclick="loadDevices()">Обновить список</button>
        <button class="btn ghost" id="refreshStatesButton" onclick="refreshStates()">Обновить состояния</button>
        <label style="display:flex;align-items:center;gap:8px;color:var(--text);font-size:13px;cursor:pointer">
            <input id="autoRefreshToggle" type="checkbox" onchange="toggleAutoRefresh(this.checked)">
            Автообновление
        </label>
        <span id="refreshStatus" class="info" style="font-size:12px">Автообновление выключено</span>
    </div>

    <div class="card settings-section" style="margin-bottom:18px">
        <h3>Добавить новое устройство</h3>

        <div class="grid">
            <div class="form-group">
                <label for="newDeviceName">Название устройства</label>
                <input id="newDeviceName" type="text" maxlength="32"
                       placeholder="Например: свет в спальне" autocomplete="off">
            </div>

            <div class="form-group">
                <label for="newDeviceId">Device ID</label>
                <input id="newDeviceId" type="text" maxlength="64"
                       placeholder="ID устройства из Tuya Smart Life" autocomplete="off">
            </div>

            <div class="form-group">
                <label for="newDeviceProperty">Property Code</label>
                <input id="newDeviceProperty" type="text" maxlength="32"
                       value="switch_1" placeholder="switch_1" autocomplete="off">
            </div>
        </div>

        <button id="addDeviceButton" class="btn primary" onclick="addDevice()">
            Добавить устройство
        </button>
        <div id="addDeviceMessage" class="message"></div>
        <div class="info">Можно добавить до 4 дополнительных устройств. Всего поддерживается до 10 устройств.</div>
    </div>

    <div id="devicesList" class="grid">
        <div class="empty">Загрузка устройств...</div>
    </div>

</section>

<section id="settings" class="tab">

    <h2>Настройки</h2>
    <div class="subtitle">Конфигурация сервера</div>

    <div class="card settings-section">

        <h3>Tuya Cloud</h3>

        <div class="form-group">
            <label>Access ID</label>
            <input id="tuyaId" type="text" autocomplete="off">
        </div>

        <div class="form-group">
            <label>Access Secret</label>
            <div class="password-wrap">
                <input id="tuyaSecret" type="password"
                       autocomplete="new-password"
                       placeholder="Оставьте пустым, чтобы не менять">
                <button class="password-toggle" type="button"
                        aria-label="Показать Access Secret"
                        title="Показать/скрыть"
                        onclick="togglePassword('tuyaSecret', this)">
                    <svg viewBox="0 0 24 24" aria-hidden="true">
                        <path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"></path>
                        <circle cx="12" cy="12" r="3"></circle>
                    </svg>
                </button>
            </div>
        </div>

        <div class="form-group">
            <label>Адрес сервера Tuya</label>
            <input id="tuyaUrl" type="text">
        </div>

        <button class="btn primary" onclick="saveTuya()">Сохранить Tuya</button>

        <div id="tuyaMessage" class="message"></div>

    </div>

    <div class="card settings-section">

        <h3>Xiaozhi MCP</h3>

        <div class="form-group">
            <label>MCP Endpoint (с токеном)</label>
            <div class="password-wrap">
                <input id="mcpEndpoint" type="password"
                       autocomplete="new-password"
                       placeholder="Вставьте полный MCP Endpoint">
                <button class="password-toggle" type="button"
                        aria-label="Показать MCP Endpoint"
                        title="Показать/скрыть"
                        onclick="togglePassword('mcpEndpoint', this)">
                    <svg viewBox="0 0 24 24" aria-hidden="true">
                        <path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"></path>
                        <circle cx="12" cy="12" r="3"></circle>
                    </svg>
                </button>
            </div>
        </div>

        <p class="info">
            Endpoint сохраняется в памяти ESP32.
            Новое подключение MCP будет установлено после перезагрузки.
        </p>

        <button class="btn primary" onclick="saveMcp()">Сохранить MCP</button>

        <div id="mcpMessage" class="message"></div>

    </div>

    <div class="card settings-section">

        <h3>Системные настройки</h3>

        <div class="form-group">
            <label>Интервал опроса устройств (мс)</label>
            <input id="pollInterval" type="number" min="1000" max="60000">
        </div>

        <div class="form-group">
            <label>NTP сервер 1</label>
            <input id="ntp1" type="text">
        </div>

        <div class="form-group">
            <label>NTP сервер 2</label>
            <input id="ntp2" type="text">
        </div>

        <div class="form-group">
            <label>NTP сервер 3</label>
            <input id="ntp3" type="text">
        </div>

        <div class="form-group">
            <label>Количество попыток синхронизации NTP</label>
            <input id="ntpAttempts" type="number" min="1" max="120">
        </div>

        <div class="form-group">
            <label>Задержка между попытками (мс)</label>
            <input id="ntpDelay" type="number" min="100" max="5000">
        </div>

        <button class="btn primary" onclick="saveSystem()">Сохранить системные настройки</button>

        <div id="systemMessage" class="message"></div>

    </div>

</section>

<section id="system" class="tab">

    <h2>Система</h2>
    <div class="subtitle">Информация о сервере</div>

    <div class="grid">

        <div class="card">
            <div class="card-title">Платформа</div>
            <div class="card-value">ESP32</div>
        </div>

        <div class="card">
            <div class="card-title">Веб-сервер</div>
            <div class="card-value">HTTP :80</div>
        </div>

        <div class="card">
            <div class="card-title">Интеграция</div>
            <div class="card-value">Tuya Cloud</div>
        </div>

    </div>

    <div class="card" style="margin-top:18px">
        <div class="card-title">Память настроек</div>
        <p class="info">
            Параметры Tuya, MCP и системы хранятся во внутренней
            энергонезависимой памяти ESP32.
        </p>
    </div>

    <div class="card" style="margin-top:18px">
        <div class="card-title">Управление сервером</div>
        <p class="info">
            Перезагрузка остановит текущие соединения и заново запустит ESP32.
            Сохранённые настройки не будут удалены.
        </p>
        <button class="btn red" onclick="restartServer(this)">Перезагрузить ESP32</button>
        <div id="restartMessage" class="message"></div>
    </div>

</section>

<section id="logs" class="tab">

    <h2>Журнал событий</h2>
    <div class="subtitle">События веб-интерфейса и управления</div>

    <div style="margin-bottom:15px">
        <button class="btn ghost" onclick="clearLog()">Очистить журнал</button>
    </div>

    <div class="log-box" id="logBox"></div>

</section>

</main>

<footer>
    Xiaozhi · Tuya Server — ESP32
</footer>

<script>

let data = [];
let stateTimer = null;
let stateRequestRunning = false;
let autoRefreshEnabled = false;

// =============================================================
// ПЕРЕКЛЮЧЕНИЕ ВКЛАДОК
// =============================================================

function showTab(id, button) {

    document.querySelectorAll('.tab').forEach(el => {
        el.classList.remove('active');
    });

    document.querySelectorAll('nav button').forEach(el => {
        el.classList.remove('active');
    });

    document.getElementById(id).classList.add('active');

    if (button) button.classList.add('active');

    // Фоновый опрос работает только пока открыта вкладка «Устройства».
    if (id !== 'devices') {
        stopAutoRefreshTimer();
    }

    if (id === 'devices') {
        loadDevices();
    }

    if (id === 'settings') {
        loadSettings();
    }
}

// =============================================================
// СООБЩЕНИЯ НАСТРОЕК
// =============================================================

function showMessage(id, message, error = false) {

    let element = document.getElementById(id);

    element.textContent = message;
    element.className = error ? 'message error' : 'message';
}

// Показать или скрыть введённый секрет
function togglePassword(id, button) {
    const input = document.getElementById(id);
    if (!input) return;

    const show = input.type === 'password';
    input.type = show ? 'text' : 'password';

    button.setAttribute(
        'aria-label',
        (show ? 'Скрыть ' : 'Показать ') + id
    );

    button.innerHTML = show
        ? '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M3 3l18 18"></path><path d="M10.6 10.6a2 2 0 002.8 2.8"></path><path d="M9.9 5.2A10.8 10.8 0 0112 5c6.4 0 10 7 10 7a17 17 0 01-3.1 3.8"></path><path d="M6.2 6.2C3.5 8 2 12 2 12s3.6 7 10 7c1.4 0 2.7-.3 3.8-.8"></path></svg>'
        : '<svg viewBox="0 0 24 24" aria-hidden="true"><path d="M2 12s3.6-7 10-7 10 7 10 7-3.6 7-10 7S2 12 2 12z"></path><circle cx="12" cy="12" r="3"></circle></svg>';
}

// =============================================================
// ЗАГРУЗКА НАСТРОЕК
// =============================================================

async function loadSettings() {

    try {

        let response = await fetch('/api/settings');

        if (!response.ok) {
            throw new Error('HTTP ' + response.status);
        }

        let s = await response.json();

        document.getElementById('tuyaId').value = s.tuyaId || '';
        document.getElementById('tuyaSecret').value = s.tuyaSecret || '';
        document.getElementById('tuyaUrl').value = s.tuyaUrl || '';
        document.getElementById('mcpEndpoint').value = s.mcpEndpoint || '';

        document.getElementById('pollInterval').value = s.pollInterval || 5000;

        document.getElementById('ntp1').value = s.ntp1 || '';
        document.getElementById('ntp2').value = s.ntp2 || '';
        document.getElementById('ntp3').value = s.ntp3 || '';

        document.getElementById('ntpAttempts').value = s.ntpAttempts || 60;
        document.getElementById('ntpDelay').value = s.ntpDelay || 500;

        addLog('WebUI', 'Настройки загружены');

    } catch (error) {

        addLog('Ошибка', 'Не удалось загрузить настройки: ' + error.message, true);
    }
}

// =============================================================
// СОХРАНЕНИЕ TUYA
// =============================================================

async function saveTuya() {

    let payload = {
        accessId: document.getElementById('tuyaId').value.trim(),
        accessSecret: document.getElementById('tuyaSecret').value,
        serverUrl: document.getElementById('tuyaUrl').value.trim()
    };

    try {

        let response = await fetch('/api/settings/tuya', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(payload)
        });

        let result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(result.error || 'Ошибка сохранения');
        }

        // Не очищаем поле: введённый секрет остаётся видимым/скрытым в форме.
        showMessage('tuyaMessage', 'Настройки Tuya сохранены');

        addLog('Settings', 'Настройки Tuya сохранены');

    } catch (error) {

        showMessage('tuyaMessage', error.message, true);
        addLog('Ошибка', error.message, true);
    }
}

// =============================================================
// СОХРАНЕНИЕ MCP
// =============================================================

async function saveMcp() {

    let endpoint = document.getElementById('mcpEndpoint').value.trim();

    if (!endpoint) {
        showMessage('mcpMessage', 'Введите MCP Endpoint', true);
        return;
    }

    try {

        let response = await fetch('/api/settings/mcp', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({ endpoint: endpoint })
        });

        let result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(result.error || 'Ошибка сохранения');
        }

        // Оставляем Endpoint в поле после сохранения.
        showMessage(
            'mcpMessage',
            'MCP Endpoint сохранён. Перезагрузите ESP32 для применения.'
        );

        addLog('Settings', 'MCP Endpoint сохранён');

    } catch (error) {

        showMessage('mcpMessage', error.message, true);
        addLog('Ошибка', error.message, true);
    }
}

// =============================================================
// СОХРАНЕНИЕ СИСТЕМНЫХ НАСТРОЕК
// =============================================================

async function saveSystem() {

    let payload = {
        pollInterval: Number(document.getElementById('pollInterval').value),
        ntp1: document.getElementById('ntp1').value.trim(),
        ntp2: document.getElementById('ntp2').value.trim(),
        ntp3: document.getElementById('ntp3').value.trim(),
        ntpAttempts: Number(document.getElementById('ntpAttempts').value),
        ntpDelay: Number(document.getElementById('ntpDelay').value)
    };

    try {

        let response = await fetch('/api/settings/system', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify(payload)
        });

        let result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(result.error || 'Ошибка сохранения');
        }

        showMessage('systemMessage', 'Системные настройки сохранены');

        addLog('Settings', 'Системные настройки сохранены');

    } catch (error) {

        showMessage('systemMessage', error.message, true);
        addLog('Ошибка', error.message, true);
    }
}

// =============================================================
// ПЕРЕЗАГРУЗКА ESP32
// =============================================================

async function restartServer(button) {
    if (!confirm('Перезагрузить ESP32? Все текущие соединения временно прервутся.')) {
        return;
    }

    if (button) button.disabled = true;

    showMessage('restartMessage', 'Отправляем команду перезагрузки...');
    addLog('WebUI', 'Запрошена перезагрузка ESP32');

    try {
        const response = await fetch('/api/restart', { method: 'POST' });
        const result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(result.error || ('HTTP ' + response.status));
        }

        showMessage('restartMessage', 'ESP32 перезагружается. Подождите несколько секунд и обновите страницу.');
    } catch (error) {
        // При успешном принятии команды соединение может оборваться раньше ответа браузеру.
        showMessage('restartMessage', 'Связь с ESP32 прервана. Возможно, устройство уже перезагружается.');
    }
}

// =============================================================
// ЖУРНАЛ
// =============================================================

function addLog(source, message, isError = false) {

    let box = document.getElementById('logBox');
    let time = new Date().toLocaleTimeString();

    let entry = document.createElement('div');
    entry.className = 'log-entry';

    let timeSpan = document.createElement('span');
    timeSpan.className = 'log-time';
    timeSpan.textContent = '[' + time + ']';

    let sourceSpan = document.createElement('span');
    sourceSpan.className = 'log-source';
    sourceSpan.textContent = '[' + source + ']';

    let messageSpan = document.createElement('span');

    if (isError) messageSpan.className = 'log-error';

    messageSpan.textContent = message;

    entry.appendChild(timeSpan);
    entry.appendChild(sourceSpan);
    entry.appendChild(messageSpan);

    box.appendChild(entry);
    box.scrollTop = box.scrollHeight;

    while (box.children.length > 100) {
        box.removeChild(box.firstChild);
    }
}

function clearLog() {
    document.getElementById('logBox').innerHTML = '';
    addLog('WebUI', 'Журнал очищен');
}

// =============================================================
// ДОБАВЛЕНИЕ НОВОГО УСТРОЙСТВА
// =============================================================

async function addDevice() {

    const nameInput = document.getElementById('newDeviceName');
    const idInput = document.getElementById('newDeviceId');
    const propertyInput = document.getElementById('newDeviceProperty');
    const button = document.getElementById('addDeviceButton');

    const name = nameInput.value.trim();
    const deviceId = idInput.value.trim();
    const propertyCode = propertyInput.value.trim();

    if (!name || !deviceId || !propertyCode) {
        showMessage('addDeviceMessage', 'Заполните все три поля.', true);
        return;
    }

    button.disabled = true;
    showMessage('addDeviceMessage', 'Сохранение устройства...');

    try {
        const response = await fetch('/api/device/add', {
            method: 'POST',
            headers: { 'Content-Type': 'application/json' },
            body: JSON.stringify({
                name: name,
                deviceId: deviceId,
                propertyCode: propertyCode
            })
        });

        const result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(result.error || ('HTTP ' + response.status));
        }

        showMessage('addDeviceMessage', 'Устройство «' + name + '» добавлено.');
        addLog('WebUI', 'Добавлено устройство: ' + name);

        nameInput.value = '';
        idInput.value = '';
        propertyInput.value = 'switch_1';

        await loadDevices();

    } catch (error) {
        showMessage('addDeviceMessage', error.message, true);
        addLog('Ошибка', 'Добавление устройства: ' + error.message, true);
    } finally {
        button.disabled = false;
    }
}

// =============================================================
// УДАЛЕНИЕ ДОПОЛНИТЕЛЬНОГО УСТРОЙСТВА
// =============================================================

async function deleteDevice(index, button) {

    const device = data[index];

    if (!device || device.removable !== true) {
        return;
    }

    if (!confirm(
        'Удалить устройство «' + device.name +
        '»?\n\nОно будет удалено из ESP32 и списка голосового помощника.'
    )) {
        return;
    }

    if (button) button.disabled = true;

    addLog('WebUI', 'Удаление устройства: ' + device.name);

    try {

        const response = await fetch('/api/device/delete', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                deviceId: device.id
            })
        });

        const result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(
                result.error || ('HTTP ' + response.status)
            );
        }

        addLog('WebUI', 'Устройство удалено: ' + device.name);

        await loadDevices();

    } catch (error) {

        showMessage(
            'addDeviceMessage',
            'Ошибка удаления: ' + error.message,
            true
        );

        addLog(
            'Ошибка',
            'Удаление устройства: ' + error.message,
            true
        );

        if (button) button.disabled = false;
    }
}

// =============================================================
// ЗАГРУЗКА СПИСКА УСТРОЙСТВ
// =============================================================

async function loadDevices() {

    const container = document.getElementById('devicesList');

    container.innerHTML =
        '<div class="empty">Загрузка устройств...</div>';

    try {

        let response = await fetch('/api/devices');

        if (!response.ok) {
            throw new Error('HTTP ' + response.status);
        }

        let result = await response.json();

        data = result.devices || [];

        document.getElementById('deviceCount').textContent = data.length;

        renderDevices();

        addLog('WebUI', 'Список устройств загружен: ' + data.length);

        // При выключенном автообновлении запросы состояний не отправляются.
        // При включении опрос запускается только на открытой вкладке устройств.
        updateAutoRefreshTimer();

    } catch (error) {

        container.innerHTML =
            '<div class="empty">Не удалось загрузить устройства</div>';

        addLog('Ошибка', error.message, true);
    }
}

// =============================================================
// ОТОБРАЖЕНИЕ КАРТОЧЕК
// =============================================================


function renderDevices() {

    const container = document.getElementById('devicesList');

    container.innerHTML = '';

    if (data.length === 0) {
        container.innerHTML =
            '<div class="empty">Устройства не найдены</div>';
        return;
    }

    data.forEach((device, index) => {

        let card = document.createElement('div');
        card.className = 'device-card';

        let name = document.createElement('div');
        name.className = 'device-name';
        name.textContent = device.name;

        let status = document.createElement('div');
        status.className = 'status unknown';
        status.textContent = 'Получение состояния...';

        let id = document.createElement('div');
        id.className = 'device-id';
        id.textContent = 'ID: ' + device.id;

        let code = document.createElement('div');
        code.className = 'device-code';
        code.textContent = 'Property: ' + device.code;

        let footer = document.createElement('div');
        footer.className = 'device-footer';

        let onButton = document.createElement('button');
        onButton.className = 'btn green';
        onButton.textContent = 'Включить';

        let offButton = document.createElement('button');
        offButton.className = 'btn red';
        offButton.textContent = 'Выключить';

        onButton.onclick = () => controlDevice(index, true);
        offButton.onclick = () => controlDevice(index, false);

        footer.appendChild(onButton);
        footer.appendChild(offButton);

        // Кнопка удаления только для дополнительных устройств
        if (device.removable === true) {

            let deleteButton = document.createElement('button');
            deleteButton.className = 'btn ghost';
            deleteButton.textContent = 'Удалить';

            deleteButton.onclick = () =>
                deleteDevice(index, deleteButton);

            footer.appendChild(deleteButton);
        }

        card.appendChild(name);
        card.appendChild(status);
        card.appendChild(id);
        card.appendChild(code);
        card.appendChild(footer);

        container.appendChild(card);
    });
}


// =============================================================
// ПРИМЕНЕНИЕ СОСТОЯНИЯ
// =============================================================

function applyDeviceState(index) {

    let device = data[index];

    let card = document.getElementById('devicesList')
        .children[index];

    if (!device || !card) return;

    let status = card.querySelector('.status');
    let buttons = card.querySelectorAll('button');

    let onButton = buttons[0];
    let offButton = buttons[1];

    onButton.classList.remove('selected-on');
    offButton.classList.remove('selected-off');

    if (!device.available) {

        status.className = 'status unknown';
        status.textContent = 'Нет данных от Tuya';

        return;
    }

    if (device.state === true) {

        onButton.classList.add('selected-on');

        status.className = 'status';
        status.textContent = '● Включено';

    } else {

        offButton.classList.add('selected-off');

        status.className = 'status offline';
        status.textContent = '● Выключено';
    }
}

// =============================================================
// АВТООБНОВЛЕНИЕ СОСТОЯНИЙ
// =============================================================

function isDevicesTabActive() {
    const tab = document.getElementById('devices');
    return tab && tab.classList.contains('active');
}

function stopAutoRefreshTimer() {
    if (stateTimer !== null) {
        clearInterval(stateTimer);
        stateTimer = null;
    }
}

function updateAutoRefreshTimer() {
    if (!autoRefreshEnabled || !isDevicesTabActive()) {
        stopAutoRefreshTimer();
        return;
    }

    if (stateTimer === null) {
        // Один запрос сразу при включении, затем периодические запросы.
        refreshStates();
        stateTimer = setInterval(refreshStates, )UIHTML"
CONFIG_STRINGIFY(DEVICE_STATE_POLL_INTERVAL)
R"UIHTML();
    }
}

function toggleAutoRefresh(enabled) {
    autoRefreshEnabled = enabled;

    const status = document.getElementById('refreshStatus');
    if (status) {
        status.textContent = enabled
            ? 'Автообновление включено'
            : 'Автообновление выключено';
    }

    if (enabled) {
        addLog('WebUI', 'Автообновление состояний включено');
    } else {
        stopAutoRefreshTimer();
        addLog('WebUI', 'Автообновление состояний выключено');
    }

    updateAutoRefreshTimer();
}

// =============================================================
// ЧТЕНИЕ СОСТОЯНИЙ
// =============================================================

async function refreshStates() {

    if (stateRequestRunning || data.length === 0) {
        return;
    }

    stateRequestRunning = true;

    try {

        let response = await fetch('/api/states');

        if (!response.ok) {
            throw new Error('HTTP ' + response.status);
        }

        let result = await response.json();

        let states = result.states || [];

        states.forEach(item => {

            let index = data.findIndex(device => device.id === item.id);

            if (index < 0) return;

            data[index].available = item.available === true;

            if (data[index].available) {
                data[index].state = item.state === true;
            }

            applyDeviceState(index);
        });

    } catch (error) {

        console.error('Ошибка чтения состояний:', error);

        addLog('Ошибка', 'Не удалось обновить состояния: ' + error.message, true);

    } finally {

        stateRequestRunning = false;
    }
}

// =============================================================
// УПРАВЛЕНИЕ УСТРОЙСТВАМИ
// =============================================================

async function controlDevice(index, state) {

    let device = data[index];

    if (!device) return;

    let card = document.getElementById('devicesList')
        .children[index];

    if (!card) return;

    let buttons = card.querySelectorAll('button');

    let onButton = buttons[0];
    let offButton = buttons[1];

    onButton.disabled = true;
    offButton.disabled = true;

    addLog(
        'WebUI',
        (state ? 'Включение: ' : 'Выключение: ') + device.name
    );

    try {

        let response = await fetch('/api/device', {
            method: 'POST',
            headers: {
                'Content-Type': 'application/json'
            },
            body: JSON.stringify({
                name: device.name,
                state: state
            })
        });

        let result = await response.json();

        if (!response.ok || !result.success) {
            throw new Error(
                result.error || 'Ошибка управления устройством'
            );
        }

        addLog(
            'Tuya',
            device.name + ' → ' +
            (state ? 'ON' : 'OFF') +
            ' — команда отправлена'
        );

        // Обновляем карточку сразу после успешного ответа Tuya API.
        // Реальное состояние дополнительно подтвердится очередным опросом.
        data[index].state = state;
        data[index].available = true;
        applyDeviceState(index);

    } catch (error) {

        console.error(error);

        addLog(
            'Ошибка',
            device.name + ': ' + error.message,
            true
        );

        alert(
            'Не удалось управлять устройством:\n' +
            device.name + '\n\n' +
            error.message
        );

    } finally {

        onButton.disabled = false;
        offButton.disabled = false;
    }
}

// =============================================================
// ЗАПУСК
// =============================================================

loadDevices();

addLog('WebUI', 'Веб-интерфейс запущен');

</script>

</body>
</html>
)UIHTML";


// =============================================================
// ВСПОМОГАТЕЛЬНЫЙ ОТВЕТ JSON
// =============================================================

static void sendJsonError(
    int statusCode,
    const String& message
) {

    JsonDocument response;

    response["success"] = false;
    response["error"] = message;

    String json;
    serializeJson(response, json);

    server.send(
        statusCode,
        "application/json; charset=utf-8",
        json
    );
}

// =============================================================
// API: ДОБАВЛЕНИЕ УСТРОЙСТВА
// =============================================================

static void handleAddDevice() {

    if (webTuya == nullptr || webSettings == nullptr) {
        sendJsonError(500, "TuyaClient или SettingsManager не подключен");
        return;
    }

    JsonDocument request;
    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    String name = request["name"].as<String>();
    String deviceId = request["deviceId"].as<String>();
    String propertyCode = request["propertyCode"].as<String>();

    name.trim();
    deviceId.trim();
    propertyCode.trim();

    if (name.isEmpty() || deviceId.isEmpty() || propertyCode.isEmpty()) {
        sendJsonError(400, "Заполните название, Device ID и Property Code");
        return;
    }

    if (name.length() > 32 || deviceId.length() > 64 ||
        propertyCode.length() > 32) {
        sendJsonError(400, "Превышена допустимая длина одного из полей");
        return;
    }

    // Общий лимит TuyaClient — 10 устройств.
    if (webTuya->getDeviceCount() >= 10) {
        sendJsonError(409, "Достигнут общий лимит: 10 устройств");
        return;
    }

    // Проверяем дубликаты по всему рабочему списку.
    for (uint8_t i = 0; i < webTuya->getDeviceCount(); i++) {

        String existingName;
        String existingId;
        String existingProperty;

        if (!webTuya->getDeviceInfo(
                i,
                existingName,
                existingId,
                existingProperty
            )) {
            continue;
        }

        if (existingName.equalsIgnoreCase(name) ||
            existingId == deviceId) {

            sendJsonError(
                409,
                "Устройство с таким названием или Device ID уже есть"
            );
            return;
        }
    }

    // Сначала сохраняем устройство в энергонезависимую память.
    if (!webSettings->addSavedDevice(name, deviceId, propertyCode)) {
        sendJsonError(
            400,
            "Не удалось сохранить устройство. Проверьте дубликаты и лимит дополнительных устройств"
        );
        return;
    }

    // Добавляем устройство в рабочий список TuyaClient.
    if (!webTuya->addDevice(
            name.c_str(),
            deviceId.c_str(),
            propertyCode.c_str()
        )) {

        String errorMessage = webTuya->getLastError();

        // Отменяем сохранение, если регистрация в TuyaClient не удалась.
        webSettings->removeSavedDevice(deviceId);

        sendJsonError(
            500,
            "Не удалось зарегистрировать устройство в TuyaClient: " +
            errorMessage
        );
        return;
    }

    // Сообщаем основной программе об изменении списка.
    if (deviceListChangedCallback != nullptr) {
        deviceListChangedCallback();
    }

    JsonDocument response;
    response["success"] = true;
    response["name"] = name;
    response["deviceId"] = deviceId;
    response["propertyCode"] = propertyCode;
    response["count"] = webTuya->getDeviceCount();

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );

    Serial.print("[WebUI] Добавлено новое устройство: ");
    Serial.println(name);
}
// =============================================================
// API: УДАЛЕНИЕ ДОПОЛНИТЕЛЬНОГО УСТРОЙСТВА
// =============================================================

static void handleDeleteDevice() {

    if (webTuya == nullptr || webSettings == nullptr) {
        sendJsonError(500, "TuyaClient или SettingsManager не подключен");
        return;
    }

    JsonDocument request;

    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    String deviceId = request["deviceId"].as<String>();
    deviceId.trim();

    if (deviceId.isEmpty()) {
        sendJsonError(400, "Не указан Device ID");
        return;
    }

    // Ищем устройство среди дополнительных сохранённых устройств.
    String savedName;
    String savedId;
    String savedProperty;

    bool foundSaved = false;

    for (uint8_t i = 0;
         i < webSettings->getSavedDeviceCount();
         i++) {

        String name;
        String id;
        String property;

        if (webSettings->getSavedDevice(
                i,
                name,
                id,
                property
            )) {

            if (id == deviceId) {
                savedName = name;
                savedId = id;
                savedProperty = property;
                foundSaved = true;
                break;
            }
        }
    }

    // Заводские устройства удалять запрещено.
    if (!foundSaved) {
        sendJsonError(
            403,
            "Это заводское устройство или оно не найдено"
        );
        return;
    }

    // Проверяем наличие устройства в рабочем списке TuyaClient.
    bool foundRuntime = false;

    for (uint8_t i = 0;
         i < webTuya->getDeviceCount();
         i++) {

        String name;
        String id;
        String property;

        if (webTuya->getDeviceInfo(
                i,
                name,
                id,
                property
            )) {

            if (id == deviceId) {
                foundRuntime = true;
                break;
            }
        }
    }

    if (!foundRuntime) {
        sendJsonError(
            404,
            "Устройство отсутствует в рабочем списке TuyaClient"
        );
        return;
    }

    // Сначала удаляем устройство из рабочего списка.
    if (!webTuya->removeDevice(deviceId.c_str())) {

        sendJsonError(
            500,
            "Не удалось удалить устройство из TuyaClient: " +
            webTuya->getLastError()
        );
        return;
    }

    // Затем удаляем его сохранённую запись из NVS.
    if (!webSettings->removeSavedDevice(deviceId)) {

        // Если NVS не удалось обновить, восстанавливаем устройство
        // в рабочем списке, чтобы не потерять его в текущем сеансе.
        bool restored = webTuya->addDevice(
            savedName.c_str(),
            savedId.c_str(),
            savedProperty.c_str()
        );

        if (!restored) {
            Serial.println(
                "[WebUI] ВНИМАНИЕ: не удалось восстановить устройство после ошибки NVS!"
            );
        }

        sendJsonError(
            500,
            "Не удалось удалить устройство из энергонезависимой памяти"
        );
        return;
    }

    // Уведомляем основную программу об изменении списка устройств.
    if (deviceListChangedCallback != nullptr) {
        deviceListChangedCallback();
    }

    JsonDocument response;

    response["success"] = true;
    response["name"] = savedName;
    response["deviceId"] = deviceId;
    response["count"] = webTuya->getDeviceCount();

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );

    Serial.print("[WebUI] Устройство удалено: ");
    Serial.println(savedName);
}
// =============================================================
// API: СПИСОК УСТРОЙСТВ
// =============================================================


static void handleDevices() {

    if (webTuya == nullptr || webSettings == nullptr) {

        server.send(
            500,
            "application/json",
            "{\"devices\":[],\"error\":\"TuyaClient или SettingsManager не подключен\"}"
        );

        return;
    }

    JsonDocument response;
    JsonArray devices = response["devices"].to<JsonArray>();

    uint8_t count = webTuya->getDeviceCount();

    for (uint8_t i = 0; i < count; i++) {

        String name;
        String deviceId;
        String propertyCode;

        if (!webTuya->getDeviceInfo(
                i,
                name,
                deviceId,
                propertyCode
            )) {
            continue;
        }

        // Проверяем, сохранено ли устройство как дополнительное
        bool removable = false;

        for (uint8_t j = 0;
             j < webSettings->getSavedDeviceCount();
             j++) {

            String savedName;
            String savedId;
            String savedProperty;

            if (webSettings->getSavedDevice(
                    j,
                    savedName,
                    savedId,
                    savedProperty
                )) {

                if (savedId == deviceId) {
                    removable = true;
                    break;
                }
            }
        }

        JsonObject device = devices.add<JsonObject>();

        device["name"] = name;
        device["id"] = deviceId;
        device["code"] = propertyCode;

        // Заводские устройства: false
        // Дополнительные устройства: true
        device["removable"] = removable;
    }

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );
}

// =============================================================
// API: ЧТЕНИЕ СОСТОЯНИЙ
// =============================================================

static void handleDeviceStates() {

    if (webTuya == nullptr) {

        server.send(
            500,
            "application/json",
            "{\"states\":[],\"error\":\"TuyaClient не подключен\"}"
        );

        return;
    }

    JsonDocument response;
    JsonArray states = response["states"].to<JsonArray>();

    uint8_t count = webTuya->getDeviceCount();

    for (uint8_t i = 0; i < count; i++) {

        String name;
        String deviceId;
        String propertyCode;

        if (!webTuya->getDeviceInfo(
                i,
                name,
                deviceId,
                propertyCode
            )) {
            continue;
        }

        bool state = false;

        bool available = webTuya->getDeviceState(
            deviceId.c_str(),
            propertyCode.c_str(),
            state
        );

        JsonObject item = states.add<JsonObject>();

        item["id"] = deviceId;
        item["name"] = name;
        item["available"] = available;

        if (available) {
            item["state"] = state;
        } else {
            item["error"] = webTuya->getLastError();

            Serial.print("[WebUI] Не удалось получить состояние ");
            Serial.print(name);
            Serial.print(": ");
            Serial.println(webTuya->getLastError());
        }
    }

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );
}

// =============================================================
// API: УПРАВЛЕНИЕ TUYA
// =============================================================

static void handleDeviceControl() {

    if (webTuya == nullptr) {
        sendJsonError(500, "TuyaClient не подключен");
        return;
    }

    JsonDocument request;

    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    const char* name = request["name"];

    if (name == nullptr || !request["state"].is<bool>()) {
        sendJsonError(400, "Не указаны name или state");
        return;
    }

    bool state = request["state"].as<bool>();

    Serial.print("[WebUI] Управление устройством: ");
    Serial.println(name);

    Serial.print("[WebUI] Команда: ");
    Serial.println(state ? "ON" : "OFF");

    bool success = webTuya->setDevice(name, state);

    JsonDocument response;

    response["success"] = success;
    response["name"] = name;
    response["state"] = state;

    if (!success) {
        response["error"] = webTuya->getLastError();
    }

    String json;
    serializeJson(response, json);

    server.send(
        success ? 200 : 502,
        "application/json; charset=utf-8",
        json
    );

    if (success) {
        Serial.println("[WebUI] Команда Tuya выполнена успешно!");
    } else {
        Serial.print("[WebUI] Ошибка Tuya: ");
        Serial.println(webTuya->getLastError());
    }
}

// =============================================================
// API: ПОЛУЧЕНИЕ НАСТРОЕК
// =============================================================

static void handleGetSettings() {

    if (webSettings == nullptr) {
        sendJsonError(500, "SettingsManager не подключен");
        return;
    }

    const AppSettings& s = webSettings->get();

    JsonDocument response;

    response["tuyaId"] = s.tuyaAccessId;
    response["tuyaSecret"] = s.tuyaAccessSecret;
    response["tuyaUrl"] = s.tuyaServerUrl;
    response["mcpEndpoint"] = s.mcpEndpoint;

    // Секреты возвращаются после прохождения Basic Auth веб-панели.

    response["pollInterval"] = s.deviceStatePollInterval;

    response["ntp1"] = s.ntpServer1;
    response["ntp2"] = s.ntpServer2;
    response["ntp3"] = s.ntpServer3;

    response["ntpAttempts"] = s.ntpSyncTimeoutAttempts;
    response["ntpDelay"] = s.ntpSyncDelayMs;

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );
}

// =============================================================
// API: СОХРАНЕНИЕ TUYA
// =============================================================

static void handleSaveTuya() {

    if (webSettings == nullptr) {
        sendJsonError(500, "SettingsManager не подключен");
        return;
    }

    JsonDocument request;

    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    String accessId = request["accessId"] | "";
    String accessSecret = request["accessSecret"] | "";
    String serverUrl = request["serverUrl"] | "";

    const AppSettings& current = webSettings->get();

    // Пустой Secret означает: оставить старый.
    if (accessSecret.length() == 0) {
        accessSecret = current.tuyaAccessSecret;
    }

    if (serverUrl.length() == 0) {
        sendJsonError(400, "Не указан адрес Tuya Cloud");
        return;
    }

    bool success = webSettings->saveTuya(
        accessId,
        accessSecret,
        serverUrl
    );

    if (!success) {
        sendJsonError(
            400,
            "Не удалось сохранить Tuya. Проверьте Access ID, Secret и HTTPS адрес."
        );
        return;
    }

    JsonDocument response;
    response["success"] = true;

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );

    Serial.println("[WebUI] Настройки Tuya сохранены");
}

// =============================================================
// API: СОХРАНЕНИЕ MCP
// =============================================================

static void handleSaveMcp() {

    if (webSettings == nullptr) {
        sendJsonError(500, "SettingsManager не подключен");
        return;
    }

    JsonDocument request;

    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    String endpoint = request["endpoint"] | "";

    if (endpoint.length() == 0) {
        sendJsonError(400, "Не указан MCP Endpoint");
        return;
    }

    bool success = webSettings->saveMcp(endpoint);

    if (!success) {
        sendJsonError(
            400,
            "Не удалось сохранить MCP Endpoint. Проверьте адрес ws:// или wss://"
        );
        return;
    }

    JsonDocument response;
    response["success"] = true;

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );

    Serial.println("[WebUI] MCP Endpoint сохранён");
}

// =============================================================
// API: СОХРАНЕНИЕ СИСТЕМНЫХ НАСТРОЕК
// =============================================================

static void handleSaveSystem() {

    if (webSettings == nullptr) {
        sendJsonError(500, "SettingsManager не подключен");
        return;
    }

    JsonDocument request;

    DeserializationError error =
        deserializeJson(request, server.arg("plain"));

    if (error) {
        sendJsonError(400, "Ошибка JSON");
        return;
    }

    if (!request["pollInterval"].is<uint32_t>() ||
        !request["ntpAttempts"].is<uint16_t>() ||
        !request["ntpDelay"].is<uint16_t>()) {

        sendJsonError(400, "Проверьте числовые параметры");
        return;
    }

    uint32_t pollInterval =
        request["pollInterval"].as<uint32_t>();

    String ntp1 = request["ntp1"] | "";
    String ntp2 = request["ntp2"] | "";
    String ntp3 = request["ntp3"] | "";

    uint16_t attempts =
        request["ntpAttempts"].as<uint16_t>();

    uint16_t delayMs =
        request["ntpDelay"].as<uint16_t>();

    bool success = webSettings->saveSystem(
        pollInterval,
        ntp1,
        ntp2,
        ntp3,
        attempts,
        delayMs
    );

    if (!success) {
        sendJsonError(
            400,
            "Не удалось сохранить настройки. Проверьте диапазоны значений и NTP серверы."
        );
        return;
    }

    JsonDocument response;
    response["success"] = true;

    String json;
    serializeJson(response, json);

    server.send(
        200,
        "application/json; charset=utf-8",
        json
    );

    Serial.println("[WebUI] Системные настройки сохранены");
}

// =============================================================
// ЗАПУСК WEB-СЕРВЕРА
// =============================================================

void WebServerUI_begin(
    TuyaClient& tuya,
    SettingsManager& settings,
    DeviceListChangedCallback callback
) {
    webTuya = &tuya;
    webSettings = &settings;
    deviceListChangedCallback = callback;

    server.on("/", HTTP_GET, []() {

        if (!checkAuth()) return;

        server.send_P(
            200,
            "text/html; charset=utf-8",
            PAGE
        );
    });

    // Устройства

    server.on("/api/devices", HTTP_GET, []() {
        if (!checkAuth()) return;
        handleDevices();
    });

    server.on("/api/device/add", HTTP_POST, []() {
        if (!checkAuth()) return;
        handleAddDevice();
    });
    
    server.on("/api/device/delete", HTTP_POST, []() {
    if (!checkAuth()) return;
    handleDeleteDevice();
});

    server.on("/api/states", HTTP_GET, []() {
        if (!checkAuth()) return;
        handleDeviceStates();
    });

    server.on("/api/device", HTTP_POST, []() {
        if (!checkAuth()) return;
        handleDeviceControl();
    });

    // Настройки

    server.on("/api/settings", HTTP_GET, []() {
        if (!checkAuth()) return;
        handleGetSettings();
    });

    server.on("/api/settings/tuya", HTTP_POST, []() {
        if (!checkAuth()) return;
        handleSaveTuya();
    });

    server.on("/api/settings/mcp", HTTP_POST, []() {
        if (!checkAuth()) return;
        handleSaveMcp();
    });

    server.on("/api/settings/system", HTTP_POST, []() {
        if (!checkAuth()) return;
        handleSaveSystem();
    });

    server.on("/api/restart", HTTP_POST, []() {
        if (!checkAuth()) return;

        JsonDocument response;
        response["success"] = true;
        response["message"] = "Перезагрузка ESP32";

        String json;
        serializeJson(response, json);
        server.send(200, "application/json; charset=utf-8", json);

        Serial.println("[WebUI] Запрошена перезагрузка ESP32");
        delay(500);
        ESP.restart();
    });

    server.onNotFound([]() {

        if (!checkAuth()) return;

        server.send(
            404,
            "text/plain; charset=utf-8",
            "Not found"
        );
    });

    server.begin();

    Serial.println("[WebUI] HTTP сервер запущен");
    Serial.println("[WebUI] Порт: 80");
}

// =============================================================
// ОБРАБОТКА WEB-СЕРВЕРА
// =============================================================

void WebServerUI_loop() {
    server.handleClient();
}
