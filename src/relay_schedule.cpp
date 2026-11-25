#include "relay_schedule.h"
#include "nvs_config.h"
#include <RTClib.h>

extern uint32_t getRtcUnixTime();

// Stored config (mirrors NVS contents)
static RelayScheduleConfig schedules[MAX_RELAYS];

// --- Runtime scheduler state (not persisted) ---
static unsigned long phaseStartMs[MAX_RELAYS];
static bool phaseIsOn[MAX_RELAYS];
static bool schedulerReady = false;

// Apply callback (drives hardware + MQTT confirmation, owned by main.cpp)
static void (*applyCallback)(uint8_t relayIndex, bool turnOn) = nullptr;

// Fan speed callback (applies PWM target when an ON phase starts, main.cpp)
static void (*fanSpeedCallback)(uint8_t fanIndex, uint8_t speedPercent) = nullptr;

// (CRC + NVS persistence moved to the nvs_config module, which owns the
//  EEPROM region for both schedules and fan speeds)

static bool persistSchedules() {
    return NvsConfig::saveSchedules(schedules);
}

static void startOnPhase(uint8_t idx) {
    phaseIsOn[idx] = true;
    phaseStartMs[idx] = millis();
    if (applyCallback) {
        applyCallback(idx, true);
    }
    // Apply the configured fan speed at every ON-phase start so fans never
    // run at a stale/default PWM value after being cycled off
    if (schedules[idx].enabled && schedules[idx].fanIndex != 0 && fanSpeedCallback) {
        fanSpeedCallback(schedules[idx].fanIndex, schedules[idx].fanSpeed);
    }
}

static void startOffPhase(uint8_t idx) {
    phaseIsOn[idx] = false;
    phaseStartMs[idx] = millis();
    if (applyCallback) {
        applyCallback(idx, false);
    }
}

void relayScheduleInit() {
    bool loaded = NvsConfig::loadSchedules(schedules);
    if (!loaded) {
        Serial.println("⚠️ No valid relay schedules in NVS - using defaults");

        for (uint8_t i = 0; i < MAX_RELAYS; i++) {
            schedules[i].enabled = false;
            schedules[i].onMinutes = 20;
            schedules[i].offMinutes = 20;
            schedules[i].fanIndex = 0;
            schedules[i].fanSpeed = 0;
            schedules[i].startTime = -1;
            schedules[i].endTime = -1;
        }
        persistSchedules();  // write a valid header so next boot loads cleanly
    }

    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        phaseStartMs[i] = 0;
        phaseIsOn[i] = false;
    }
    schedulerReady = true;

    // Enabled schedules start their ON phase right away (predictable boot state)
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (schedules[i].enabled) {
            Serial.printf("⏱️ Relay %u schedule active: %u min ON / %u min OFF - starting ON phase\n",
                          i, schedules[i].onMinutes, schedules[i].offMinutes);
            startOnPhase(i);
        }
    }
}

bool relayScheduleSet(uint8_t relayIndex, bool enabled, uint32_t onMinutes, uint32_t offMinutes,
                      uint8_t fanIndex, uint8_t fanSpeed,
                      int startTime, int endTime) {
    if (!schedulerReady) {
        Serial.println("❌ Relay scheduler not initialized");
        return false;
    }
    if (relayIndex >= MAX_RELAYS && relayIndex != RELAY_INDEX_ALL) {
        Serial.printf("❌ Invalid relay index for schedule: %u\n", relayIndex);
        return false;
    }
    if (enabled && (onMinutes == 0 || offMinutes == 0 ||
                    onMinutes > 1440 || offMinutes > 1440)) {
        Serial.println("❌ Schedule durations must be 1..1440 minutes (24 h)");
        return false;
    }
    if (fanIndex != 0 && fanIndex != 1 && fanIndex != 2 && fanIndex != RELAY_INDEX_ALL) {
        Serial.println("❌ Invalid fan index for schedule (0=none, 1, 2, 255=both)");
        return false;
    }
    if (fanSpeed > 100) {
        Serial.println("❌ Fan speed must be 0..100");
        return false;
    }

    bool timeMode = (startTime >= 0 && endTime >= 0);
    if (timeMode) {
        if (startTime > 1439 || endTime > 1439) {
            Serial.println("❌ Time window must be 0..1439 minutes");
            return false;
        }
        if (startTime == endTime) {
            Serial.println("❌ Time window start and end must differ");
            return false;
        }
    } else {
        if (enabled && (onMinutes == 0 || offMinutes == 0 ||
                        onMinutes > 1440 || offMinutes > 1440)) {
            Serial.println("❌ Schedule durations must be 1..1440 minutes (24 h)");
            return false;
        }
    }

    const uint8_t first = (relayIndex == RELAY_INDEX_ALL) ? 0 : relayIndex;
    const uint8_t last  = (relayIndex == RELAY_INDEX_ALL) ? MAX_RELAYS - 1 : relayIndex;

    for (uint8_t i = first; i <= last; i++) {
        schedules[i].enabled = enabled;
        schedules[i].onMinutes = onMinutes;
        schedules[i].offMinutes = offMinutes;
        schedules[i].fanIndex = fanIndex;
        schedules[i].fanSpeed = fanSpeed;
        schedules[i].startTime = timeMode ? (int16_t)startTime : -1;
        schedules[i].endTime = timeMode ? (int16_t)endTime : -1;
        if (enabled) {
            String fanInfo = "";
            if (fanIndex != 0) {
                fanInfo = " + fan" + String(fanIndex == RELAY_INDEX_ALL ? "s (both)" : String(fanIndex)) +
                          " @ " + String(fanSpeed) + "%";
            }
            Serial.printf("⏱️ Relay %u schedule SET: %u min ON / %u min OFF%s - starting ON phase\n",
                          i, onMinutes, offMinutes, fanInfo.c_str());
            startOnPhase(i);
        } else {
            Serial.printf("⏱️ Relay %u schedule CLEARED - turning relay OFF immediately\n", i);
            phaseIsOn[i] = false;
            phaseStartMs[i] = 0;
            if (applyCallback) {
                applyCallback(i, false);
            }
        }
    }

    return persistSchedules();
}

bool relaySchedulePhase(uint8_t relayIndex) {
    if (relayIndex < MAX_RELAYS) {
        return phaseIsOn[relayIndex];
    }
    return false;
}

RelayScheduleConfig relayScheduleGet(uint8_t relayIndex) {
    if (relayIndex < MAX_RELAYS) {
        return schedules[relayIndex];
    }
    RelayScheduleConfig empty = {false, 0, 0};
    return empty;
}

void relayScheduleLoop() {
    if (!schedulerReady) {
        return;
    }

    uint32_t rtcNow = getRtcUnixTime();
    bool timeValid = rtcNow >= 1577836800UL;  // after 2020

    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (!schedules[i].enabled) {
            continue;
        }

        // Time-window mode
        if (schedules[i].startTime >= 0 && schedules[i].endTime >= 0) {
            if (!timeValid) {
                continue;
            }
            DateTime dt(rtcNow);
            int nowMin = dt.hour() * 60 + dt.minute();
            bool desired;
            if (schedules[i].startTime <= schedules[i].endTime) {
                desired = (nowMin >= schedules[i].startTime && nowMin < schedules[i].endTime);
            } else {
                desired = (nowMin >= schedules[i].startTime || nowMin < schedules[i].endTime);
            }

            if (desired != phaseIsOn[i]) {
                phaseIsOn[i] = desired;
                phaseStartMs[i] = millis();
                if (applyCallback) {
                    applyCallback(i, desired);
                }
                if (desired && schedules[i].fanIndex != 0 && fanSpeedCallback) {
                    fanSpeedCallback(schedules[i].fanIndex, schedules[i].fanSpeed);
                }
                Serial.printf("⏱️ Relay %u time window: %s (now=%02d:%02d, %d-%d)\n",
                              i, desired ? "ON" : "OFF", dt.hour(), dt.minute(),
                              schedules[i].startTime, schedules[i].endTime);
            }
            continue;
        }

        // Cycle mode
        if (phaseStartMs[i] == 0) {
            continue;
        }

        unsigned long now = millis();
        unsigned long elapsed = now - phaseStartMs[i];

        if (phaseIsOn[i]) {
            if (elapsed >= schedules[i].onMinutes * 60000UL) {
                Serial.printf("⏱️ Relay %u schedule: ON phase done -> OFF for %u min\n",
                              i, schedules[i].offMinutes);
                startOffPhase(i);
            }
        } else {
            if (elapsed >= schedules[i].offMinutes * 60000UL) {
                Serial.printf("⏱️ Relay %u schedule: OFF phase done -> ON for %u min\n",
                              i, schedules[i].onMinutes);
                startOnPhase(i);
            }
        }
    }
}

void relayScheduleSetApplyCallback(void (*cb)(uint8_t relayIndex, bool turnOn)) {
    applyCallback = cb;
}

void relayScheduleSetFanSpeedCallback(void (*cb)(uint8_t fanIndex, uint8_t speedPercent)) {
    fanSpeedCallback = cb;
}

String relayScheduleStatusJson() {
    String json = "{\"schedules\":[";
    for (uint8_t i = 0; i < MAX_RELAYS; i++) {
        if (i > 0) json += ",";
        json += "{\"relay\":" + String(i);
        json += ",\"enabled\":" + String(schedules[i].enabled ? "true" : "false");
        json += ",\"on_min\":" + String(schedules[i].onMinutes);
        json += ",\"off_min\":" + String(schedules[i].offMinutes);
        json += ",\"fan\":" + String(schedules[i].fanIndex);
        json += ",\"speed\":" + String(schedules[i].fanSpeed);
        json += ",\"start_time\":" + String(schedules[i].startTime);
        json += ",\"end_time\":" + String(schedules[i].endTime);
        json += ",\"phase\":\"" + String(phaseIsOn[i] ? "on" : "off") + "\"";
        json += "}";
    }
    json += "]}";
    return json;
}
