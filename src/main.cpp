#include <Arduino.h>
#include "pico_mqtt_relay_client.h"
#include "relay_command.h"
#include "PCF8574.h"


PCF8574 pcf8574(0x20);

// Relay configuration
// GPIO pins for ESP8266 (NodeMCU)
// D1 = GPIO5, D2 = GPIO4, D3 = GPIO0, D4 = GPIO2, D5 = GPIO14, D6 = GPIO12, D7 = GPIO13, D8 = GPIO15
// constexpr int RELAY_PINS[MAX_RELAYS] = {
//     5,   // Relay 0 - D1 
//     4,   // Relay 1 - D2 
//     0,   // Relay 2 - D3 
//     2,   // Relay 3 - D4 
//     14,  // Relay 4 - D5
//     12,  // Relay 5 - D6
//     13,  // Relay 6 - D7
//     15   // Relay 7 - D8
// };

// Relay states
bool relayStates[MAX_RELAYS] = {false};
unsigned long relayEndTimes[MAX_RELAYS] = {0};

// MQTT Relay client
PicoMqttRelayClient mqttRelayClient;

/**
 * @brief Set relay state
 * @param relayIndex Relay index (0-7)
 * @param state true = ON, false = OFF
 */
void setRelayState(uint8_t relayIndex, bool state) {
    if (relayIndex >= MAX_RELAYS) {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
        return;
    }
    pcf8574.digitalWrite(relayIndex, state ? HIGH : LOW);// PCF8574 is active HIGH
    relayStates[relayIndex] = state;
    Serial.printf("Relay %u : %s\n", relayIndex,state ? "ON":"OFF");
    
    // digitalWrite(RELAY_PINS[relayIndex], state ? LOW : HIGH);  // Relays are active LOW
    // relayStates[relayIndex] = state;
    // Serial.printf("Relay %u: %s\n", relayIndex, state ? "ON" : "OFF");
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
 * @brief Initialize relay pins
 */
void initializeRelays() {
    for ( int i = 0; i < MAX_RELAYS; i++)
    {
        pcf8574.pinMode(i,OUTPUT);
        pcf8574.digitalWrite(i,LOW);// Start with all relays OFF
        relayStates[i]=false;
    }
    Serial.println("Relays initialized via PCF8574");
    // for (int i = 0; i < MAX_RELAYS; i++) {
    //     pinMode(RELAY_PINS[i], OUTPUT);
    //     digitalWrite(RELAY_PINS[i], HIGH);  // Start with all relays OFF (active LOW)
    //     relayStates[i] = false;
    // }
    // Serial.println("Relays initialized");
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

void setup() {
    // Initialize Serial
    Serial.begin(115200);

    Serial.println("\n=== ESP8266 Suvo Relay Controller ===");
    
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
        Serial.println("\n✅ WiFi connected to broker AP!");
        Serial.printf("IP Address: %s\n", WiFi.localIP().toString().c_str());
    } else {
        Serial.println("\n❌ WiFi connection to broker AP failed!");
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
