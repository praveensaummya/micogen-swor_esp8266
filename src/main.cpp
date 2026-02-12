#include <Arduino.h>
#include <Wire.h>
#include "pico_mqtt_relay_client.h"
#include "relay_command.h"
#include "PCF8574.h"
#include "config.h"


// PCF8574 I2C relay expander with custom SDA/SCL pins
PCF8574 pcf8574(PCF8574_I2C_ADDRESS, PCF8574_SDA_PIN, PCF8574_SCL_PIN);

// Relay states
bool relayStates[MAX_RELAYS] = {false};
unsigned long relayEndTimes[MAX_RELAYS] = {0};

// MQTT Relay client
PicoMqttRelayClient mqttRelayClient;

/**
 * @brief Set relay state using active LOW logic (matching user's PCF8574 pattern)
 * @param relayIndex Relay index (0-7)
 * @param state true = ON, false = OFF
 */
void setRelayState(uint8_t relayIndex, bool state) {
    if (relayIndex >= MAX_RELAYS) {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
        return;
    }
    
    // PCF8574 relay boards typically use active LOW logic
    // LOW = relay ON, HIGH = relay OFF
    #if RELAY_ACTIVE_LOW
    pcf8574.digitalWrite(relayIndex, state ? LOW : HIGH);
    #else
    pcf8574.digitalWrite(relayIndex, state ? HIGH : LOW);
    #endif
    
    relayStates[relayIndex] = state;
    Serial.printf("Relay %u : %s\n", relayIndex, state ? "ON":"OFF");
}

/**
 * @brief Handle relay command callback from MQTT
 * @param relayIndex Relay index (0-7 or 255 for all)
 * @param durationMs Duration in milliseconds (0 = turn off)
 * @param command Command type (CMD_OFF, CMD_ON, CMD_PULSE)
 */
void handleRelayCommand(uint8_t relayIndex, uint32_t durationMs, uint8_t command) {
    Serial.printf("Relay command: index=%u, duration=%ums, cmd=%u\n", 
                 relayIndex, durationMs, command);
    
    if (relayIndex == RELAY_INDEX_ALL) {
        // Control all relays
        for (int i = 0; i < MAX_RELAYS; i++) {
            relayIndex = i;
            // Fall through to individual handling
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
                    }
                    break;
            }
        }
    } else {
        // Control single relay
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
    }
}

/**
 * @brief Initialize relay pins (matching user's PCF8574 pattern)
 */
void initializeRelays() {
    Serial.println("Initializing PCF8574 relay expander...");
    
    // Manual pin initialization (matching user's pattern)
    pcf8574.pinMode(P0, OUTPUT);
    pcf8574.pinMode(P1, OUTPUT);
    pcf8574.pinMode(P2, OUTPUT);
    pcf8574.pinMode(P4, OUTPUT);
    pcf8574.pinMode(P5, OUTPUT);
    pcf8574.pinMode(P6, OUTPUT);
    pcf8574.pinMode(P7, OUTPUT);
    
    // Start with all relays OFF (HIGH = OFF for active LOW relays)
    pcf8574.digitalWrite(P0, HIGH);
    pcf8574.digitalWrite(P1, HIGH);
    pcf8574.digitalWrite(P2, HIGH);
    pcf8574.digitalWrite(P4, HIGH);
    pcf8574.digitalWrite(P5, HIGH);
    pcf8574.digitalWrite(P6, HIGH);
    pcf8574.digitalWrite(P7, HIGH);
    
    // Initialize state tracking (manual - matching user's pattern)
    relayStates[0] = false;
    relayStates[1] = false;
    relayStates[2] = false;
    relayStates[3] = false;
    relayStates[4] = false;
    relayStates[5] = false;
    relayStates[6] = false;
    relayStates[7] = false;
    
    // Check PCF8574 initialization status
    if (pcf8574.begin()) {
        Serial.println("PCF8574 initialized successfully");
    } else {
        Serial.println("ERROR: PCF8574 initialization failed!");
    }
    
    Serial.println("Relays initialized (active LOW logic)");
}

/**
 * @brief Check relay timers for pulse commands
 */
void checkRelayTimers() {
    unsigned long currentTime = millis();
    
    for (int i = 0; i < MAX_RELAYS; i++) {
        if (relayEndTimes[i] > 0 && currentTime >= relayEndTimes[i]) {
            // Timer expired, turn off relay
            setRelayState(i, false);
            relayEndTimes[i] = 0;
            Serial.printf("Relay %u pulse complete\n", i);
        }
    }
}

/**
 * @brief Print current relay status (matching user's pattern)
 */
void printRelayStatus() {
    bool r1 = !pcf8574.digitalRead(P0);
    bool r2 = !pcf8574.digitalRead(P1);
    bool r3 = !pcf8574.digitalRead(P2);
    bool r5 = !pcf8574.digitalRead(P4);
    bool r6 = !pcf8574.digitalRead(P5);
    bool r7 = !pcf8574.digitalRead(P6);
    bool r8 = !pcf8574.digitalRead(P7);
    
    Serial.println("=== Relay Status ===");
    Serial.print("  Relay 1 (P0): "); Serial.println(r1 ? "ON" : "OFF");
    Serial.print("  Relay 2 (P1): "); Serial.println(r2 ? "ON" : "OFF");
    Serial.print("  Relay 3 (P2): "); Serial.println(r3 ? "ON" : "OFF");
    Serial.print("  Relay 5 (P4): "); Serial.println(r5 ? "ON" : "OFF");
    Serial.print("  Relay 6 (P5): "); Serial.println(r6 ? "ON" : "OFF");
    Serial.print("  Relay 7 (P6): "); Serial.println(r7 ? "ON" : "OFF");
    Serial.print("  Relay 8 (P7): "); Serial.println(r8 ? "ON" : "OFF");
    Serial.println("====================");
}

void setup() {
    // Initialize Serial
    Serial.begin(115200);

    Serial.println("=== ESP8266 Suvo Relay Controller ===");
    
    // Initialize relay pins
    initializeRelays();
    
    // Set device as a Wi-Fi Station (required for MQTT)
    WiFi.mode(WIFI_STA);
    
    // Connect to broker's WiFi AP
    Serial.println("📡 Connecting to broker WiFi AP...");
    WiFi.begin("MushroomFarm_AP", "mushroom123");
    
    // Wait for WiFi connection with timeout
    unsigned long wifiStartTime = millis();
    const unsigned long WIFI_CONNECT_TIMEOUT = 10000; // 10 seconds
    
    while (WiFi.status() != WL_CONNECTED && (millis() - wifiStartTime) < WIFI_CONNECT_TIMEOUT) {
        delay(500);
        Serial.print(".");
    }
    
    if (WiFi.status() == WL_CONNECTED) {
        Serial.println("✅ WiFi connected to broker AP!");
        Serial.printf("IP Address: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("❌ WiFi connection to broker AP failed!");
        Serial.println("💡 Check broker WiFi AP is running and credentials are correct");
        return;
    }
    
    // Initialize MQTT client
    Serial.println("Initializing PicoMQTT Relay Client...");
    if (!mqttRelayClient.initialize(MQTT_BROKER_IP, MQTT_BROKER_PORT,
                                    MQTT_CLIENT_ID_RELAY, MQTT_USERNAME, MQTT_PASSWORD)) {
        Serial.println("PicoMQTT Relay Client initialization failed!");
    } else {
        Serial.println("PicoMQTT Relay Client initialized successfully");
        
        // Set the relay command callback
        mqttRelayClient.setCommandCallback(handleRelayCommand);
        
        // Print status
        Serial.println(mqttRelayClient.getStatusString());
    }
    
    // Print initial relay status
    printRelayStatus();
    
    Serial.println("=== Setup Complete ===");
}

void loop() {
    // Update MQTT client
    mqttRelayClient.update();
    
    // Check relay timers for pulse commands
    checkRelayTimers();
    
    // Small delay to prevent excessive CPU usage
    delay(10);
}
