#ifndef MQTT_CONFIG_H
#define MQTT_CONFIG_H

#include <Arduino.h>

// --- MQTT CONFIGURATION ---
// MQTT broker settings for the ESP8266 relay client
#include "secrets.h"   // MQTT_BROKER_SSID/PASSWORD (farm AP), MQTT_USERNAME,
                       // MQTT_PASSWORD - gitignored, see include/secrets_template.h
#define MQTT_BROKER_IP "192.168.4.1"  // Static softAP IP of the brain hub; assigned
                                      // by the ESP32 when its softAP starts
#define MQTT_BROKER_PORT 1883
#define MQTT_CLIENT_ID_RELAY "mushroom_farm_relay"

// --- MQTT TOPIC DEFINITIONS ---
// Relay control topics
#define MQTT_TOPIC_RELAYS_CONTROL "mushroom_farm/relays/control"
#define MQTT_TOPIC_RELAYS_STATUS "mushroom_farm/relays/status"
#define MQTT_TOPIC_RELAYS_STATUS_FULL "mushroom_farm/relays/status/full"

// Time sync topic
#define MQTT_TOPIC_TIME_SYNC "mushroom_farm/time/sync"
#define MQTT_TOPIC_TIME_REQUEST "mushroom_farm/time/request"
#define MQTT_TOPIC_TIME_CURRENT "mushroom_farm/time/current"
#define MQTT_TOPIC_TIME_STORED "mushroom_farm/time/stored"

// System topics
#define MQTT_TOPIC_SYSTEM_STATUS "mushroom_farm/system/status"
#define MQTT_TOPIC_SYSTEM_COMMANDS "mushroom_farm/system/commands"
//fan speed topics
#define MQTT_TOPIC_FAN_CONTROL "mushroom_farm/fans/control"
#define MQTT_TOPIC_FAN_STATUS "mushroom_farm/fans/status"

// Relay periodic schedule topics (per-relay on/off cycling, persisted to NVS)
#define MQTT_TOPIC_RELAYS_SCHEDULE "mushroom_farm/relays/schedule"
#define MQTT_TOPIC_RELAYS_SCHEDULE_STATUS "mushroom_farm/relays/schedule/status"
// --- MQTT QoS LEVELS ---
#define MQTT_QOS_0 0  // At most once
#define MQTT_QOS_1 1  // At least once
#define MQTT_QOS_2 2  // Exactly once

// --- MQTT RETAIN FLAGS ---
#define MQTT_RETAIN_FALSE false
#define MQTT_RETAIN_TRUE true

// --- MQTT CONNECTION SETTINGS ---
#define MQTT_KEEPALIVE 60
#define MQTT_CLEAN_SESSION true
#define MQTT_RECONNECT_DELAY 10000  // 10 seconds

// --- MQTT MESSAGE TIMEOUT ---
#define MQTT_MESSAGE_TIMEOUT 10000  // 10 seconds

// --- MQTT CLIENT CONFIGURATION ---
#define MQTT_BUFFER_SIZE 512
#define MQTT_MAX_TOPIC_LENGTH 64
#define MQTT_MAX_PAYLOAD_LENGTH 256

// --- MQTT RETRY CONFIGURATION ---
#define MQTT_MAX_RETRIES 3
#define MQTT_RETRY_DELAY 2000  // 2 seconds between retries

// --- MQTT DATA PUBLISHING INTERVAL ---
#define MQTT_PUBLISH_INTERVAL 20000  // 20 seconds

// --- MQTT SUBSCRIPTION TOPICS FOR ESP8266 ---
#define MQTT_SUBSCRIBE_TOPICS_COUNT 5
static const char* MQTT_SUBSCRIBE_TOPICS[] = {
    MQTT_TOPIC_RELAYS_CONTROL,
    MQTT_TOPIC_TIME_SYNC,
    MQTT_TOPIC_TIME_REQUEST,
    MQTT_TOPIC_FAN_CONTROL,
    MQTT_TOPIC_RELAYS_SCHEDULE
};

// --- MQTT SUBSCRIPTION QOS LEVELS ---
static const int MQTT_SUBSCRIBE_QOS[] = {
    MQTT_QOS_1,  // Relay control - at least once
    MQTT_QOS_0,  // Time sync - at most once
    MQTT_QOS_0,  // Time request - at most once
    MQTT_QOS_1,  // Fan control - at least once
    MQTT_QOS_1   // Relay schedule - at least once
};

// --- HELPER FUNCTIONS ---

/**
 * @brief Get the current timestamp for MQTT messages
 * @return Current timestamp in seconds since epoch
 */
inline unsigned long getMqttTimestamp() {
    return millis() / 1000;  // ESP8266 doesn't have NTP, use millis
}

/**
 * @brief Get the current timestamp for MQTT messages (millis version)
 * @return Current timestamp in milliseconds
 */
inline unsigned long getMqttTimestampMillis() {
    return millis();
}

/**
 * @brief Get the current timestamp as ISO 8601 string
 * @param buffer Buffer to store the timestamp string
 * @param bufferSize Size of the buffer
 * @return Pointer to the buffer
 */
inline char* getMqttTimestampISO(char* buffer, size_t bufferSize) {
    snprintf(buffer, bufferSize, "1970-01-01T00:00:00+0000");
    return buffer;
}

#endif // MQTT_CONFIG_H