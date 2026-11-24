#include <Arduino.h>
#include <Wire.h>
#include <ArduinoJson.h>
#include "pico_mqtt_relay_client.h"
#include "relay_command.h"
#include "PCF8574.h"
#include "RTClib.h"
#include "config.h"
#include "fanspeed.h"
#include "relay_schedule.h"

// PCF8574 I2C relay expander with custom SDA/SCL pins
PCF8574 pcf8574(PCF8574_I2C_ADDRESS, PCF8574_SDA_PIN, PCF8574_SCL_PIN);

// DS3231 RTC module
RTC_DS3231 rtc;
static bool rtcReady = false;

// Relay states
bool relayStates[MAX_RELAYS] = {false};
unsigned long relayEndTimes[MAX_RELAYS] = {0};
unsigned long lastTimerCheck = 0;
// MQTT Relay client
PicoMqttRelayClient mqttRelayClient;

/**
 * @brief Set relay state using the configured relay polarity
 * @param relayIndex Relay index (0-7)
 * @param state true = ON, false = OFF
 */
void setRelayState(uint8_t relayIndex, bool state) {
    if (relayIndex >= MAX_RELAYS) {
        Serial.printf("Invalid relay index: %u\n", relayIndex);
        return;
    }

    bool ok = false;
    if (relayIndex >= 4) {
        // P4-P7 are active LOW
        ok = pcf8574.digitalWrite(relayIndex, state ? LOW : HIGH);
    } else {
        // P0,P1,P3 are active HIGH
        ok = pcf8574.digitalWrite(relayIndex, state ? HIGH : LOW);
    }
    if (!ok) {
        delay(5);
        if (relayIndex >= 4) {
            ok = pcf8574.digitalWrite(relayIndex, state ? LOW : HIGH);
        } else {
            ok = pcf8574.digitalWrite(relayIndex, state ? HIGH : LOW);
        }
        if (!ok) {
            Serial.printf("⚠️ I2C write failed for relay %u\n", relayIndex);
        }
    }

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
        // Start all relays OFF: P0-P2 active LOW -> HIGH; P3-P7 active HIGH -> LOW.
        pcf8574.digitalWrite(P0, LOW);
        pcf8574.digitalWrite(P1, LOW);
        pcf8574.digitalWrite(P2, LOW);
        pcf8574.digitalWrite(P4, HIGH);
        pcf8574.digitalWrite(P5, HIGH);
        pcf8574.digitalWrite(P6, HIGH);
        pcf8574.digitalWrite(P7, HIGH);
    } else {
        Serial.println("ERROR: PCF8574 not found at configured I2C address 0x27; check address straps, power, SDA=D2, SCL=D1, and pull-ups");
    }
    
    Serial.println("Relays initialized (active HIGH logic)");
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
    bool r1 = pcf8574.digitalRead(P0);
    bool r2 = pcf8574.digitalRead(P1);
    bool r3 = pcf8574.digitalRead(P2);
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

/**
 * @brief Initialize DS3231 RTC module
 */
void initializeRTC() {
    Serial.println("Initializing DS3231 RTC...");

    // Both the PCF8574 and DS3231 share the ESP8266 hardware I2C bus.
    // Reassert the project's configured pins before probing the RTC.
    Wire.begin(PCF8574_SDA_PIN, PCF8574_SCL_PIN);
    Wire.setClock(100000);

    bool rtcAddressSeen = false;
    Serial.print("I2C devices found:");
    for (uint8_t address = 1; address < 127; ++address) {
        Wire.beginTransmission(address);
        if (Wire.endTransmission() == 0) {
            Serial.printf(" 0x%02X", address);
            if (address == 0x68) rtcAddressSeen = true;
        }
    }
    Serial.println();
    if (!rtcAddressSeen) {
        Serial.println("DS3231 address 0x68 did not respond; check RTC power, GND, SDA/D2, SCL/D1, and wiring");
    }
    
    if (!rtc.begin()) {
        Serial.println("ERROR: DS3231 initialization failed (expected I2C address 0x68)");
        rtcReady = false;
        return;
    }
    rtcReady = true;
    
    // Check if RTC lost power
    if (rtc.lostPower()) {
        Serial.println("RTC lost power, time needs to be set");
    } else {
        Serial.println("RTC initialized successfully");
    }
    
    // Print current RTC time (UTC)
    DateTime now = rtc.now();
    Serial.printf("RTC Time (UTC): %02d:%02d:%02d\n", now.hour(), now.minute(), now.second());
    Serial.printf("RTC Date (UTC): %02d/%02d/%04d\n", now.day(), now.month(), now.year());
    
    // Print local time (GMT+5:30)
    time_t localUnix = now.unixtime() + RTC_TIMEZONE_OFFSET_SECONDS;
    DateTime localTime = DateTime(localUnix);
    Serial.printf("Local Time (GMT+5:30): %02d:%02d:%02d\n", localTime.hour(), localTime.minute(), localTime.second());
    Serial.printf("Local Date (GMT+5:30): %02d/%02d/%04d\n", localTime.day(), localTime.month(), localTime.year());
}

/**
 * @brief Handle time sync command from MQTT
 * @param unixTime Unix timestamp to set (UTC)
 */
void handleTimeSync(uint32_t unixTime) {
    Serial.printf("Received time sync (UTC): %u\n", unixTime);

    if (!rtcReady) {
        Serial.println("ERROR: RTC is unavailable; time sync was not saved");
        return;
    }
    // Reject clearly invalid timestamps (before 2020 or beyond 2099, the
    // supported DS3231/RTClib calendar range).
    if (unixTime < 1577836800UL || unixTime >= 4102444800UL) {
        Serial.println("ERROR: Unix timestamp is outside the supported 2020-2099 range");
        return;
    }
    
    // Set RTC time (UTC)
    rtc.adjust(DateTime(unixTime));
    
    // Print UTC time
    DateTime now = rtc.now();
    if (now.unixtime() < 1577836800UL || now.unixtime() >= 4102444800UL ||
        (now.unixtime() + 5 < unixTime) || (now.unixtime() > unixTime + 5)) {
        Serial.printf("ERROR: RTC read-back mismatch (requested %lu, read %lu); check I2C/RTC wiring and address\n",
                      static_cast<unsigned long>(unixTime), static_cast<unsigned long>(now.unixtime()));
        return;
    }
    Serial.println("RTC time updated successfully");
    Serial.printf("New RTC Time (UTC): %02d:%02d:%02d\n", now.hour(), now.minute(), now.second());
    Serial.printf("New RTC Date (UTC): %02d/%02d/%04d\n", now.day(), now.month(), now.year());
    
    // Print local time (GMT+5:30)
    time_t localUnix = now.unixtime() + RTC_TIMEZONE_OFFSET_SECONDS;
    DateTime localTime = DateTime(localUnix);
    Serial.printf("New Local Time (GMT+5:30): %02d:%02d:%02d\n", localTime.hour(), localTime.minute(), localTime.second());
    Serial.printf("New Local Date (GMT+5:30): %02d/%02d/%04d\n", localTime.day(), localTime.month(), localTime.year());
}

/**
 * @brief Get current RTC time as Unix timestamp
 * @return Unix timestamp from RTC
 */
uint32_t getRtcUnixTime() {
    return rtc.now().unixtime();
}

/**
 * @brief Publish RTC time to MQTT (with timezone offset)
 */
void publishRtcTime() {
    if (!mqttRelayClient.isConnectedToBroker()) {
        return;
    }
    
    // Get Unix time and add timezone offset for local time
    time_t unixTime = rtc.now().unixtime() + RTC_TIMEZONE_OFFSET_SECONDS;
    DateTime localTime = DateTime(unixTime);
    
    JsonDocument doc;
    doc["unix_time"] = rtc.now().unixtime();  // UTC Unix time
    doc["local_unix_time"] = unixTime;  // Local Unix time (UTC+5:30)
    doc["timezone"] = "GMT+5:30";
    doc["year"] = localTime.year();
    doc["month"] = localTime.month();
    doc["day"] = localTime.day();
    doc["hour"] = localTime.hour();
    doc["minute"] = localTime.minute();
    doc["second"] = localTime.second();
    
    String payload;
    serializeJson(doc, payload);
    
    // Publish to current time topic
    mqttRelayClient.publishMessage(MQTT_TOPIC_TIME_CURRENT, payload);
    Serial.println("RTC time published to MQTT (current time)");
    
    // Also publish to stored time topic (for ESP32 fallback when NTP fails)
    mqttRelayClient.publishMessage(MQTT_TOPIC_TIME_STORED, payload);
    Serial.println("RTC time published to MQTT (stored time for fallback)");
}

/**
 * @brief Handle time request from MQTT
 */
void handleTimeRequest() {
    Serial.println("Received time request, publishing RTC time...");
    publishRtcTime();
}

void setup() {
    // Initialize Serial
     Serial.begin(115200); // disabled to free TX/RX pins

    Serial.println("=== ESP8266 Suvo Relay Controller ===");
    
    // Initialize relay pins
    initializeRelays();
    
    // Relay periodic schedules: load from NVS (EEPROM) and hook up the apply
    // callback that drives the hardware + publishes relays/status confirmations.
    relayScheduleSetApplyCallback([](uint8_t relayIndex, bool turnOn) {
        setRelayState(relayIndex, turnOn);
        mqttRelayClient.publishRelayStatus(relayIndex, turnOn);
    });
    // When a schedule's ON phase starts, apply the configured fan PWM speed
    relayScheduleSetFanSpeedCallback([](uint8_t fanIndex, uint8_t speedPercent) {
        handleFanSpeedCommand(fanIndex, speedPercent);
        mqttRelayClient.publishFanStatus();
    });
    relayScheduleInit();
    //fans initilization
    fanSpeedint();
    // Initialize RTC module
    initializeRTC();
    
    // Set device as a Wi-Fi Station (required for MQTT)
    WiFi.mode(WIFI_STA);
    
    // Connect to broker's WiFi AP (credentials from gitignored secrets.h)
    Serial.println("📡 Connecting to broker WiFi AP...");
    WiFi.begin(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD);
    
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
        
        // Set the time sync callback
        mqttRelayClient.setTimeSyncCallback(handleTimeSync);
        
        // Set the time request callback
        mqttRelayClient.setTimeRequestCallback(handleTimeRequest);
        
        // Print status
        Serial.println(mqttRelayClient.getStatusString());

        // Example usage
        for (int i = 0; i < MQTT_SUBSCRIBE_TOPICS_COUNT; i++) {
        Serial.println(MQTT_SUBSCRIBE_TOPICS[i]);
        }
       
    }
    
    // Print initial relay status
    printRelayStatus();
    
    Serial.println("=== Setup Complete ===");
}

void loop() {

    // Retry WiFi connection to brain every 10s if dropped
    static unsigned long lastWifiRetry = 0;
    if (WiFi.status() != WL_CONNECTED && (millis() - lastWifiRetry >= 10000)) {
        lastWifiRetry = millis();
        Serial.println("🔄 Retrying WiFi connection to brain...");
        WiFi.begin(MQTT_BROKER_SSID, MQTT_BROKER_PASSWORD);
    }

    // Update MQTT client
    mqttRelayClient.update();

    //fanspeed control
    fanSpeedHandling();

    // Periodic relay schedules (20 min on/off, 12 h on/off, etc.)
    relayScheduleLoop();

    // Publish fan status periodically (every 10 seconds)
    static unsigned long lastFanStatusPublish = 0;
    if (millis() - lastFanStatusPublish >= 10000) {
        lastFanStatusPublish = millis();
        mqttRelayClient.publishFanStatus();
    }

    // Pulse timers are handled by PicoMqttRelayClient::update() (single owner)

}
