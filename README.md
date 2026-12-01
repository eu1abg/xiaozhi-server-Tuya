# Xiaozhi MCP Tuya ESP32 Server

A standalone ESP32-based MCP server for Tuya smart devices with a web interface for device management, configuration and control.

The project connects Tuya Smart Life devices to the Xiaozhi AI assistant through the MCP protocol. It also provides a built-in web interface for managing devices, changing settings and monitoring the system.

## Features

- ESP32-based standalone MCP server.(the core 3.3.13)
- Integration with Tuya Smart Life / Tuya Cloud
- Xiaozhi MCP connection over WebSocket
- Web interface for device management and control
- Real-time device state retrieval from Tuya Cloud
- Add and remove additional Tuya devices through the web interface
- Persistent configuration storage using ESP32 NVS
- Wi-Fi and Tuya Cloud configuration
- System information and diagnostic logs
- mDNS access via `http://xiaozhi-server.local`

## Hardware

- ESP32 DevKit V1 (ESP32-WROOM-32)

## Software

- Arduino IDE
- ESP32 board package
- Required Arduino libraries used by the project

## Project Structure

```text
xiaozhi-server-Tuya/
│
├── mcpserver.ino
├── config.h
├── devices.h
│
├── TuyaClient.h
├── TuyaClient.cpp
│
├── WebSocketMCP.h
├── WebSocketMCP.cpp
│
├── WebServerUI.h
├── WebServerUI.cpp
│
├── SettingsManager.h
├── SettingsManager.cpp
│
├── README.md
└── LICENSE
```

## Device Limits

Current project limits:

- Up to **20 additional devices** stored in ESP32 NVS.
- Up to **20 devices** in the `TuyaClient` runtime device list.

These limits are defined in the source code:

| File | Constant | Value |
|---|---|---:|
| `TuyaClient.h` | `MAX_DEVICES` | 20 |
| `SettingsManager.h` | `MAX_SAVED_DEVICES` | 20 |

The runtime device list has a total capacity of 20 devices. Factory-configured devices and additional devices share this capacity.

The actual number of devices available through Tuya Cloud may also depend on the Tuya account, cloud project and subscription limits.

## Configuration

Before uploading the firmware, open `config.h` and enter your own settings.

Main configuration parameters:

| Parameter | Description |
|---|---|
| `WIFI_SSID` | Wi-Fi network name |
| `WIFI_PASS` | Wi-Fi password |
| `MCP_ENDPOINT` | Xiaozhi MCP WebSocket endpoint, including its token |
| `TUYA_ACCESS_ID` | Tuya Cloud Access ID |
| `TUYA_ACCESS_SECRET` | Tuya Cloud Access Secret |
| `TUYA_SERVER_URL` | Tuya Cloud API endpoint |
| `WEB_UI_USER` | Web interface username |
| `WEB_UI_PASSWORD` | Web interface password |

The default web interface credentials are:

```text
Username: admin
Password: admin
```

You can change these values in `config.h` if required.

**Important:** Do not publish your real Wi-Fi credentials, Tuya keys, MCP endpoint or other personal access information in a public repository.

## Adding Tuya Devices

Factory-configured devices are defined in `devices.h`.

Example:

```cpp
static const TuyaDeviceConfig TUYA_DEVICES[] = {
    {"Living room light", "YOUR_DEVICE_ID", "switch_1"},
    {"Heater", "YOUR_DEVICE_ID", "switch_1"}
};
```

Additional devices can be added and removed through the web interface.

Additional device information is stored in ESP32 NVS and remains available after reboot.

## Web Interface

The built-in web interface provides the following sections:

- **Overview** — general system information.
- **Devices** — device list and ON/OFF control.
- **Settings** — Tuya, MCP and system configuration.
- **System** — ESP32 information.
- **Logs** — diagnostic messages.

The interface uses HTTP on port 80.

After connecting to the local network, open:

```text
http://xiaozhi-server.local
```

If mDNS is unavailable, use the ESP32 IP address shown in the Serial Monitor or your router.

## MCP Tools

The server provides MCP tools for Xiaozhi:

### system-info
Returns ESP32 system information, including chip information, flash memory, free heap and network status.

### calculator
Performs basic integer addition and subtraction.

### tuya_switch
Controls Boolean Tuya device properties, such as `switch_1`.

## Memory and Partition Settings

**Important: Increase the application partition size before compiling the project.**

The standard ESP32 application partition may be too small for this firmware.

In Arduino IDE, select:

- Board: ESP32 Dev Module
- Partition Scheme: **Huge APP (No OTA)**

The project firmware requires approximately 1.33 MB of application space, so the standard partition may produce a compilation error.

The Huge APP partition provides more space for the application but generally disables OTA updates. Firmware updates can be performed through USB.

## Installation

1. Install Arduino IDE.
2. Install the ESP32 board package.
3. Install the required libraries.
4. Download or clone this repository.
5. Open `mcpserver.ino`.
6. Configure `config.h` with your own credentials and settings.
7. Select ESP32 Dev Module.
8. Select Huge APP (No OTA) partition scheme.
9. Connect the ESP32 using USB.
10. Compile and upload the firmware.

After uploading, open the Serial Monitor at **115200 baud**.

## Security Notes

- The web interface uses HTTP Basic Authentication.
- The web interface communicates over ordinary HTTP, not HTTPS. Authentication credentials are therefore not encrypted in transit.
- The default web credentials are `admin/admin`. Change them in `config.h` if you want different credentials.
- Do not expose the web interface directly to the public Internet.
- Tuya and MCP credentials are configured by the user.
- ESP32 NVS is not an encrypted secret vault.
- Avoid sharing diagnostic logs containing sensitive information.

## License

This project is distributed under the MIT License. See the `LICENSE` file for details.

## Project Status

This project is functional and intended for ESP32 users who want to integrate Tuya Smart Life devices with the Xiaozhi AI assistant using MCP.

Contributions, suggestions and improvements are welcome.
