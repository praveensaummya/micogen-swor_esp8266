# ESP8266 MQTT Relay Configuration Guide

This document explains how to configure an ESP8266 to receive MQTT relay commands from an ESP32 broker. The ESP32 broker is already set up to send relay commands over MQTT, and this guide will help you configure the ESP8266 to receive and process these commands.

## Overview

The ESP32 broker sends relay commands as JSON payloads over MQTT. The ESP8266 will act as an MQTT client, subscribing to the relevant MQTT topics and processing the relay commands.

## Prerequisites

1. **Hardware**:
   - ESP8266 (e.g., NodeMCU, Wemos D1 Mini)
   - ESP32 (acting as the MQTT broker)

2. **Software**:
   - Arduino IDE or PlatformIO
   - PicoMQTT library installed on the ESP8266
   - ArduinoJson library installed on the ESP8266

3. **Network**:
   - Both ESP32 and ESP8266 connected to the same WiFi network

## Configuration Steps

### Step 1: Install Required Libraries

Ensure the following libraries are installed on your ESP8266:

- **PicoMQTT**: For MQTT client functionality.
- **ArduinoJson**: For parsing JSON payloads.

You can install these libraries using the Arduino Library Manager or PlatformIO.

### Step 2: Configure the ESP8266 MQTT Client

Below is an example code to configure the ESP8266 as an MQTT client to receive relay commands from the ESP32 broker.

```cpp
#include <PicoMQTT.h>
#include <ArduinoJson.h>
#include <ESP8266WiFi.h>

// ESP32 Broker WiFi Credentials (from mqtt_config.h)
#define BROKER_SSID "MushroomFarm_AP" // ESP32 broker's SSID
#define BROKER_PASSWORD "mushroom123" // ESP32 broker's password

// MQTT Broker Configuration (ESP32 IP)
#define MQTT_BROKER_IP "192.168.4.1" // ESP32 broker's IP in AP mode
#define MQTT_BROKER_PORT 1883

// MQTT Topics (from mqtt_config.h)
#define MQTT_TOPIC_RELAYS_CONTROL "mushroom_farm/relays/control"

// PicoMQTT Client
PicoMQTT::Client mqtt(MQTT_BROKER_IP, MQTT_BROKER_PORT);

void setup() {
    // Initialize serial communication
    Serial.begin(115200);
    while (!Serial) {
        delay(10);
    }

    // Connect to ESP32 Broker's WiFi
    Serial.printf("Connecting to ESP32 Broker WiFi %s\n", BROKER_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(BROKER_SSID, BROKER_PASSWORD);
    while (WiFi.status() != WL_CONNECTED) {
        delay(1000);
        Serial.print(".");
    }
    Serial.println("\nWiFi connected.");
    Serial.println("IP address: " + WiFi.localIP().toString());

    // Subscribe to the relay control topic
    mqtt.subscribe(MQTT_TOPIC_RELAYS_CONTROL, [](const char * topic, Stream & stream) {
        Serial.printf("Received relay command in topic '%s':\n", topic);
        
        // Parse the JSON payload
        JsonDocument json;
        if (deserializeJson(json, stream)) {
            Serial.println("Failed to parse JSON payload.");
            return;
        }

        // Extract relay command details
        uint8_t relayIndex = json["relay_index"];
        uint32_t durationMs = json["duration_ms"];
        uint8_t command = json["command"];

        // Process the relay command
        Serial.printf("Relay Index: %d\n", relayIndex);
        Serial.printf("Duration: %lu ms\n", durationMs);
        Serial.printf("Command: %d\n", command);

        // Implement your relay control logic here
        // For example:
        if (command == 0) {
            Serial.println("Turning relay OFF");
            // Turn relay off
        } else if (command == 1) {
            Serial.println("Turning relay ON");
            // Turn relay on
        } else if (command == 2) {
            Serial.println("Pulsing relay");
            // Pulse relay for specified duration
        }
    });

    // Start the MQTT client
    mqtt.begin();
    Serial.println("MQTT client started.");
}

void loop() {
    // Handle MQTT client operations
    mqtt.loop();

    // Add any additional logic here
}
```

### Step 3: Upload the Code to ESP8266

1. Open the Arduino IDE or PlatformIO.
2. Copy the code above into a new sketch.
3. The code already includes the correct ESP32 broker credentials (`MushroomFarm_AP` and `mushroom123`).
4. The MQTT broker IP is set to `192.168.4.1`, which is the ESP32's IP in AP mode.
5. Upload the code to your ESP8266.

### Step 4: Test the Configuration

1. Ensure the ESP32 broker is running and its WiFi access point (`MushroomFarm_AP`) is active.
2. Open the serial monitor on the ESP8266 to observe the connection status and relay command processing.
3. Send a relay command from the ESP32 broker or another MQTT client to the topic `mushroom_farm/relays/control`.
4. Verify that the ESP8266 receives and processes the relay command correctly.

## Example Relay Command Payload

The ESP32 broker sends relay commands as JSON payloads to the topic `mushroom_farm/relays/control`. Below is an example of a relay command payload:

```json
{
  "relay_index": 1,
  "duration_ms": 1000,
  "command": 1
}
```

- `relay_index`: The index of the relay to control (0-7 or 255 for all relays).
- `duration_ms`: The duration in milliseconds for the pulse command (0 for turn off).
- `command`: The command type (0=OFF, 1=ON, 2=PULSE).

## MQTT Broker Details

The ESP32 broker is configured with the following details:

- **SSID**: `MushroomFarm_AP`
- **Password**: `mushroom123`
- **IP Address**: `192.168.4.1` (in AP mode)
- **Port**: `1883`
- **Relay Control Topic**: `mushroom_farm/relays/control`

## Troubleshooting

1. **WiFi Connection Issues**: Ensure the ESP8266 is connected to the ESP32 broker's WiFi network using the correct credentials.
2. **MQTT Connection Issues**: Verify the IP address and port of the ESP32 broker. Ensure the broker is running and accessible.
3. **JSON Parsing Errors**: Ensure the JSON payload sent by the ESP32 broker is correctly formatted.
4. **Serial Monitor Output**: Use the serial monitor to debug and verify the ESP8266's operations.

## Conclusion

By following this guide, you can configure an ESP8266 to receive and process MQTT relay commands from an ESP32 broker. This setup allows for remote control of relays using MQTT, providing flexibility and scalability for your IoT projects.
