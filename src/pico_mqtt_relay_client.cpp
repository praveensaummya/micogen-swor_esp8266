#include "pico_mqtt_relay_client.h"
#include "fanspeed.h"
#include "relay_schedule.h"
#include <ArduinoJson.h>
#include <PicoMQTT/incoming_packet.h>

PicoMqttRelayClient::PicoMqttRelayClient()
    : mqttClient(nullptr),
      isInitialized(false),
      isConnected(false),
      lastConnectTime(0),
      lastReconnectAttempt(0),
      lastStatusTime(0),
      brokerIp(MQTT_BROKER_IP),
      brokerPort(MQTT_BROKER_PORT),
      clientId(MQTT_CLIENT_ID_RELAY),
      username(MQTT_USERNAME),
      password(MQTT_PASSWORD),
      commandCallback(nullptr),
      timeSyncCallback(nullptr),
      timeRequestCallback(nullptr) {
    
    // Initialize relay state tracking arrays
    for (int i = 0; i < MAX_RELAYS; i++) {
        relayStates[i] = false;
        relayEndTimes[i] = 0;
    }
}

PicoMqttRelayClient::~PicoMqttRelayClient() {
    if (mqttClient) {
        delete mqttClient;
    }
}

bool PicoMqttRelayClient::initialize(
    const String& brokerIp, uint16_t brokerPort,
    const String& clientId, const String& username,
    const String& password) {
    if (isInitialized) {
        return true;
    }
    
    Serial.println("Initializing PicoMQTT Relay Client...");
    
    // Store connection settings
    this->brokerIp = brokerIp;
    this->brokerPort = brokerPort;
    this->clientId = clientId;
    this->username = username;
    this->password = password;
    
    // Initialize PicoMQTT client
    mqttClient = new PicoMQTT::Client(brokerIp.c_str(), brokerPort);
    
    isInitialized = true;
    Serial.println("PicoMQTT Relay Client initialized successfully");
    
    return true;
}

void PicoMqttRelayClient::update() {
    if (!isInitialized || !mqttClient) {
        return;
    }

    // Check if we're still connected to the broker
    bool currentlyConnected = mqttClient->connected();
    
    if (isConnected && !currentlyConnected) {
        Serial.println("⚠️  MQTT connection lost! Attempting to reconnect...");
        isConnected = false;
    }

    // Handle MQTT client operations
    mqttClient->loop();

    // Handle reconnection logic
    if (!isConnected && (millis() - lastReconnectAttempt > MQTT_RECONNECT_DELAY)) {
        Serial.println("🔄 Attempting MQTT reconnection...");
        attemptConnection();
        lastReconnectAttempt = millis();
    }

    // Check relay timers for pulse commands
    checkRelayTimers();

    // Check for relay commands (diagnostic)
    checkForRelayCommands();

    // Periodic status updates
    if (isConnected && (millis() - lastStatusTime > MQTT_PUBLISH_INTERVAL)) {
        publishSystemStatus();
        publishRelayFullStatus();
        lastStatusTime = millis();
    }
}

bool PicoMqttRelayClient::isConnectedToBroker() const {
    return isConnected;
}

String PicoMqttRelayClient::getStatusString() const {
    String status = "=== PicoMQTT Relay Client Status ===\n";
    status += "Initialized: " + String(isInitialized ? "Yes" : "No") + "\n";
    status += "Connected: " + String(isConnected ? "Yes" : "No") + "\n";
    status += "WiFi Status: " + String(WiFi.status() == WL_CONNECTED ? "Connected" : "Disconnected") + "\n";
    if (WiFi.status() == WL_CONNECTED) {
        status += "WiFi IP: " + WiFi.localIP().toString() + "\n";
    }
    status += "Client ID: " + clientId + "\n";
    status += "Broker: " + brokerIp + ":" + String(brokerPort) + "\n";
    status += "Last Connect: " + String(lastConnectTime) + "ms\n";
    return status;
}

void PicoMqttRelayClient::setCommandCallback(RelayCommandCallback callback) {
    commandCallback = callback;
}

void PicoMqttRelayClient::setTimeSyncCallback(TimeSyncCallback callback) {
    timeSyncCallback = callback;
}

void PicoMqttRelayClient::setTimeRequestCallback(TimeRequestCallback callback) {
    timeRequestCallback = callback;
}

bool PicoMqttRelayClient::isReady() const {
    return isInitialized && isConnected;
}

void PicoMqttRelayClient::publishRelayStatus(uint8_t relayIndex, bool state) {
    if (!isConnected || !mqttClient) {
        return;
    }
    
    JsonDocument doc;
    doc["relay_index"] = relayIndex;
    doc["state"] = state;
    doc["timestamp"] = getMqttTimestamp();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish using PicoMQTT
    mqttClient->publish(MQTT_TOPIC_RELAYS_STATUS, payload);
}

unsigned long PicoMqttRelayClient::getLastConnectTime() const {
    return lastConnectTime;
}

String PicoMqttRelayClient::getClientId() const {
    return clientId;
}

String PicoMqttRelayClient::getBrokerIp() const {
    return brokerIp;
}

uint16_t PicoMqttRelayClient::getBrokerPort() const {
    return brokerPort;
}

bool PicoMqttRelayClient::publishMessage(const char* topic, const String& payload) {
    if (!isConnected || !mqttClient) {
        return false;
    }
    
    return mqttClient->publish(topic, payload.c_str());
}

void PicoMqttRelayClient::checkRelayTimers() {
    unsigned long currentTime = millis();
    
    for (int i = 0; i < MAX_RELAYS; i++) {
        if (relayEndTimes[i] > 0 && currentTime >= relayEndTimes[i]) {
            // Timer expired, turn off relay
            setRelayState(i, false);
            relayEndTimes[i] = 0;
            Serial.printf("Relay %u pulse complete\n", i);
            
            // Publish status update
            publishRelayStatus(i, false);
        }
    }
}

void PicoMqttRelayClient::setRelayState(uint8_t relayIndex, bool state) {
    if (relayIndex >= MAX_RELAYS) {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
        return;
    }
    
    // Use callback if available for hardware control
    if (commandCallback) {
        commandCallback(relayIndex, 0, state ? CMD_ON : CMD_OFF);
    }
    relayStates[relayIndex] = state;
    Serial.printf("Relay %u: %s\n", relayIndex, state ? "ON" : "OFF");
}

bool PicoMqttRelayClient::getRelayState(uint8_t relayIndex) const {
    if (relayIndex >= MAX_RELAYS) {
        return false;
    }
    return relayStates[relayIndex];
}

bool PicoMqttRelayClient::checkAndFixConnection() {
    if (!isConnected) {
        attemptConnection();
        return false;
    }
    return true;
}

void PicoMqttRelayClient::attemptConnection() {
    if (!mqttClient) {
        Serial.println("MQTT client not initialized");
        return;
    }
    
    // Check if WiFi is connected before attempting MQTT connection
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("❌ WiFi not connected, cannot establish MQTT connection");
        isConnected = false;
        return;
    }
    
    Serial.println("Attempting MQTT connection...");
    Serial.printf("Broker: %s:%d\n", brokerIp.c_str(), brokerPort);
    Serial.printf("Client ID: %s\n", clientId.c_str());
    
    // Connect to broker with proper error handling
    bool connected = mqttClient->connect(
        brokerIp.c_str(),
        brokerPort,
        clientId.c_str(),
        username.c_str(),
        password.c_str()
    );
    
    if (connected) {
        isConnected = true;
        lastConnectTime = millis();
        Serial.println("✅ MQTT connected successfully");
        
        // Set up subscription after connection
        Serial.println("📡 Setting up MQTT subscription...");
        bool subSuccess = mqttClient->subscribe(MQTT_TOPIC_RELAYS_CONTROL,
            [this](char * topic, PicoMQTT::IncomingPacket & packet) {
                Serial.println("🎯 Subscription callback triggered!");
                handleRelayCommand(topic, packet);
            }
        );

        if (subSuccess) {
            Serial.println("✅ Subscribed to relay control topic");
            Serial.printf("📋 Subscribed to topic: %s\n", MQTT_TOPIC_RELAYS_CONTROL);
        } else {
            Serial.println("❌ Failed to subscribe to relay control topic");
            Serial.println("💡 This could indicate a connection issue or broker problem");
        }
        
        // Subscribe to time sync topic
        bool timeSubSuccess = mqttClient->subscribe(MQTT_TOPIC_TIME_SYNC,
            [this](char * topic, PicoMQTT::IncomingPacket & packet) {
                Serial.println("⏰ Time sync message received!");
                handleTimeSync(topic, packet);
            }
        );

        if (timeSubSuccess) {
            Serial.println("✅ Subscribed to time sync topic");
            Serial.printf("📋 Subscribed to topic: %s\n", MQTT_TOPIC_TIME_SYNC);
        } else {
            Serial.println("❌ Failed to subscribe to time sync topic");
        }
        
        // Subscribe to time request topic
        bool timeReqSubSuccess = mqttClient->subscribe(MQTT_TOPIC_TIME_REQUEST,
            [this](char * topic, PicoMQTT::IncomingPacket & packet) {
                Serial.println("⏰ Time request received!");
                if (timeRequestCallback) {
                    timeRequestCallback();
                }
            }
        );

        if (timeReqSubSuccess) {
            Serial.println("✅ Subscribed to time request topic");
            Serial.printf("📋 Subscribed to topic: %s\n", MQTT_TOPIC_TIME_REQUEST);
        } else {
            Serial.println("❌ Failed to subscribe to time request topic");
        }
        
        // Subscribe to fan control topic
        bool fanSubSuccess = mqttClient->subscribe(MQTT_TOPIC_FAN_CONTROL,
            [this](char * topic, PicoMQTT::IncomingPacket & packet) {
                Serial.println("🌀 Fan control message received!");
                handleFanCommand(topic, packet);
            }
        );

        if (fanSubSuccess) {
            Serial.println("✅ Subscribed to fan control topic");
            Serial.printf("📋 Subscribed to topic: %s\n", MQTT_TOPIC_FAN_CONTROL);
        } else {
            Serial.println("❌ Failed to subscribe to fan control topic");
        }
        
        // Subscribe to relay schedule topic (periodic on/off cycling config)
        bool schedSubSuccess = mqttClient->subscribe(MQTT_TOPIC_RELAYS_SCHEDULE,
            [this](char * topic, PicoMQTT::IncomingPacket & packet) {
                Serial.println("⏱️ Relay schedule message received!");
                handleRelaySchedule(topic, packet);
            }
        );

        if (schedSubSuccess) {
            Serial.println("✅ Subscribed to relay schedule topic");
            Serial.printf("📋 Subscribed to topic: %s\n", MQTT_TOPIC_RELAYS_SCHEDULE);
        } else {
            Serial.println("❌ Failed to subscribe to relay schedule topic");
        }
        
        // Publish connection status
        publishSystemStatus();
    } else {
        Serial.println("❌ MQTT connection failed");
        Serial.println("💡 Check broker IP, credentials, and network connection");
        isConnected = false;
    }
}

void PicoMqttRelayClient::handleRelaySchedule(char * topic, PicoMQTT::IncomingPacket & packet) {
    Serial.printf("⏱️ Schedule message in topic '%s'\n", topic);

    // Parse JSON: {"relay": 0..7|255, "enabled": bool, "on_min": n, "off_min": n}
    // or {"get": true} to request the current configs on the status topic.
    JsonDocument json;
    DeserializationError error = deserializeJson(json, packet);

    if (error) {
        Serial.print("❌ Schedule JSON parsing failed: ");
        Serial.println(error.c_str());
        return;
    }

    // Read-back request -> publish current configs and exit
    if (json["get"].as<bool>()) {
        Serial.println("📖 Schedule read request - publishing current configs");
        publishRelayScheduleStatus();
        return;
    }

    if (!json["relay"].is<uint8_t>()) {
        Serial.println("❌ Schedule message without 'relay' field");
        return;
    }

    uint8_t relayIndex = json["relay"].as<uint8_t>();
    bool enabled = json["enabled"].as<bool>();
    // Durations optional when disabling; default keeps stored values meaningful
    uint32_t onMin = json["on_min"] | 20;
    uint32_t offMin = json["off_min"] | 20;
    // Optional fan action: fan 0 = none, 1/2 = single fan, 255 = both;
    // speed 0..100 % applied every time the ON phase starts
    uint8_t fanIdx = json["fan"] | 0;
    uint8_t fanSpd = json["speed"] | 0;
    int startTime = json["start_time"].isNull() ? -1 : (int)json["start_time"];
    int endTime = json["end_time"].isNull() ? -1 : (int)json["end_time"];

    Serial.printf("⏱️ Schedule command: relay=%u enabled=%s on=%u min off=%u min fan=%u speed=%u%% start=%d end=%d\n",
                  relayIndex, enabled ? "true" : "false", onMin, offMin, fanIdx, fanSpd, startTime, endTime);

    if (relayScheduleSet(relayIndex, enabled, onMin, offMin, fanIdx, fanSpd, startTime, endTime)) {
        Serial.println("💾 Schedule saved to NVS (EEPROM)");
        // Confirm with the full current config so the brain/cloud sees the result
        publishRelayScheduleStatus();
    } else {
        Serial.println("❌ Schedule rejected (invalid parameters)");
    }
}

void PicoMqttRelayClient::publishRelayScheduleStatus() {
    if (!isConnected || !mqttClient) {
        return;
    }

    String payload = relayScheduleStatusJson();
    mqttClient->publish(MQTT_TOPIC_RELAYS_SCHEDULE_STATUS, payload);
    Serial.printf("📋 Relay schedule status published: %s\n", payload.c_str());
}

void PicoMqttRelayClient::publishRelayFullStatus() {
    if (!isConnected || !mqttClient) {
        return;
    }

    JsonDocument doc;
    JsonArray relays = doc["relays"].to<JsonArray>();
    unsigned long now = millis();
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        JsonObject r = relays.add<JsonObject>();
        r["index"] = i;
        r["state"] = relayStates[i];
        unsigned long remaining = 0;
        if (relayEndTimes[i] > now) {
            remaining = relayEndTimes[i] - now;
        }
        r["remaining_ms"] = remaining;

        RelayScheduleConfig cfg = relayScheduleGet(i);
        JsonObject sched = r["schedule"].to<JsonObject>();
        sched["enabled"] = cfg.enabled;
        sched["on_min"] = cfg.onMinutes;
        sched["off_min"] = cfg.offMinutes;
        sched["phase"] = relaySchedulePhase(i) ? "on" : "off";
    }

    String payload;
    serializeJson(doc, payload);
    mqttClient->publish(MQTT_TOPIC_RELAYS_STATUS_FULL, payload);
    Serial.printf("📋 Relay full status published: %s\n", payload.c_str());
}

void PicoMqttRelayClient::handleRelayCommand(char * topic, PicoMQTT::IncomingPacket & packet) {
    // Check if this is a time sync message
    if (strcmp(topic, MQTT_TOPIC_TIME_SYNC) == 0) {
        handleTimeSync(topic, packet);
        return;
    }
    
    // Check if this is a time request message
    if (strcmp(topic, MQTT_TOPIC_TIME_REQUEST) == 0) {
        Serial.println("Time request received, calling callback...");
        if (timeRequestCallback) {
            timeRequestCallback();
        }
        return;
    }
    
    Serial.printf("🚀 Received relay command in topic '%s':\n", topic);

    // Parse JSON from the packet
    JsonDocument json;
    DeserializationError error = deserializeJson(json, packet);

    if (error) {
        Serial.print("❌ JSON parsing failed: ");
        Serial.println(error.c_str());
        return;
    }

    // Extract command fields
    uint8_t relayIndex = json["relay_index"];
    uint32_t durationMs = json["duration_ms"];
    uint8_t command = json["command"];

    Serial.printf("✅ Command parsed: index=%u, duration=%ums, cmd=%u\n",
                 relayIndex, durationMs, command);

    // Validate and execute command
    if (relayIndex < MAX_RELAYS || relayIndex == RELAY_INDEX_ALL) {
        Serial.println("🔧 Executing relay command...");
        
        if (commandCallback) {
            Serial.println("📞 Calling command callback...");
            commandCallback(relayIndex, durationMs, command);
        } else {
            Serial.println("⚠️  No command callback set!");
        }

        // Update local state
        if (relayIndex == RELAY_INDEX_ALL) {
            Serial.println("🔄 Controlling ALL relays");
            for (int i = 0; i < MAX_RELAYS; i++) {
                updateRelayState(i, durationMs, command);
            }
        } else {
            Serial.printf("🔄 Controlling relay %u\n", relayIndex);
            updateRelayState(relayIndex, durationMs, command);
        }
    } else {
        Serial.printf("❌ Invalid relay index: %u\n", relayIndex);
    }
}

void PicoMqttRelayClient::handleFanCommand(char * topic, PicoMQTT::IncomingPacket & packet) {
    Serial.printf("🚀 Received fan command in topic '%s':\n", topic);

    // Parse JSON from the packet: {"fan": 1, "speed": 75}
    JsonDocument json;
    DeserializationError error = deserializeJson(json, packet);

    if (error) {
        Serial.print("❌ Fan command JSON parsing failed: ");
        Serial.println(error.c_str());
        return;
    }

    // Extract fan command fields
    uint8_t fanIndex = json["fan"].as<uint8_t>();
    uint8_t speed = json["speed"].as<uint8_t>();

    Serial.printf("✅ Fan command parsed: fan=%d, speed=%u%%\n", fanIndex, speed);

    // Call the fan speed handler function (defined in fanspeed.cpp)
    handleFanSpeedCommand(fanIndex, speed);
}

void PicoMqttRelayClient::handleTimeSync(char * topic, PicoMQTT::IncomingPacket & packet) {
    Serial.printf("⏰ Received time sync message on topic '%s':\n", topic);

    // Parse JSON from the packet
    JsonDocument json;
    DeserializationError error = deserializeJson(json, packet);
    
    if (error) {
        Serial.print("❌ JSON parsing failed: ");
        Serial.println(error.c_str());
        return;
    }
    
    // Extract unix_time field
    if (!json["unix_time"].is<uint32_t>()) {
        Serial.println("❌ No 'unix_time' field in message");
        return;
    }
    
    uint32_t unixTime = json["unix_time"].as<uint32_t>();
    Serial.printf("✅ Time parsed: %u\n", unixTime);
    
    if (unixTime > 0) {
        // Call time sync callback if set
        if (timeSyncCallback) {
            Serial.println("📞 Calling time sync callback...");
            timeSyncCallback(unixTime);
        } else {
            Serial.println("⚠️  No time sync callback set!");
        }
    } else {
        Serial.println("❌ Invalid time value received");
    }
}

void PicoMqttRelayClient::updateRelayState(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    switch (command) {
        case CMD_OFF:
            setRelayState(relayIndex, false);
            relayEndTimes[relayIndex] = 0;
            break;
        case CMD_ON:
            setRelayState(relayIndex, true);
            relayEndTimes[relayIndex] = 0;  // No timeout
            break;
        case CMD_PULSE:
            if (durationMs > 0) {
                setRelayState(relayIndex, true);
                relayEndTimes[relayIndex] = millis() + durationMs;
                Serial.printf("Pulse relay %u for %u ms\n", relayIndex, durationMs);
            } else {
                setRelayState(relayIndex, false);
            }
            break;
    }
    
    // Publish status update
    publishRelayStatus(relayIndex, relayStates[relayIndex]);
}

void PicoMqttRelayClient::publishSystemStatus() {
    if (!isConnected || !mqttClient) {
        return;
    }

    JsonDocument doc;
    doc["status"] = "connected";
    doc["client_id"] = clientId;
    doc["timestamp"] = getMqttTimestamp();
    doc["free_heap"] = ESP.getFreeHeap();
    doc["uptime"] = millis() / 1000;

    String payload;
    serializeJson(doc, payload);

    mqttClient->publish(MQTT_TOPIC_SYSTEM_STATUS, payload);
}

void PicoMqttRelayClient::publishFanStatus() {
    if (!isConnected || !mqttClient) {
        return;
    }

    // Get fan data from fanspeed.h variables
    extern volatile int targetFanSpeed1;
    extern volatile int targetFanSpeed2;
    extern long currentRpm1;
    extern long currentRpm2;

    JsonDocument doc;
    doc["fan1"]["target"] = targetFanSpeed1;
    doc["fan1"]["rpm"] = currentRpm1;
    doc["fan2"]["target"] = targetFanSpeed2;
    doc["fan2"]["rpm"] = currentRpm2;

    String payload;
    serializeJson(doc, payload);

    mqttClient->publish(MQTT_TOPIC_FAN_STATUS, payload);
    Serial.printf("🌀 Fan status published: %s\n", payload.c_str());
}

// Add a method to manually check for relay commands as a fallback
void PicoMqttRelayClient::checkForRelayCommands() {
    // Check if we have a stable connection
    if (!isConnected || !mqttClient || !mqttClient->connected()) {
        return;
    }

    // For PicoMQTT, the subscription callback should handle incoming messages
    // This method serves as a diagnostic check
    static unsigned long lastCheck = 0;
    if (millis() - lastCheck > 10000) { // Check every 10 seconds
        lastCheck = millis();
        Serial.println("🔍 Relay command check - waiting for messages...");
    }
}

