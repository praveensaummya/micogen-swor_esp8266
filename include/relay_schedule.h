#ifndef RELAY_SCHEDULE_H
#define RELAY_SCHEDULE_H

#include <Arduino.h>
#include "relay_command.h"   // MAX_RELAYS

/**
 * @brief Per-relay periodic on/off cycle configuration.
 *
 * Each relay can be set to cycle autonomously, e.g. fans 20 min ON / 20 min OFF,
 * lighting 720 min (12 h) ON / 720 min OFF. The config survives power loss:
 * it is persisted to the ESP8266's EEPROM-emulated flash (the NVS equivalent
 * on ESP8266) with a magic header + CRC8 so corrupt data is rejected at boot.
 */
#pragma pack(push, 1)
struct RelayScheduleConfig {
    bool enabled;          // true = schedule active for this relay
    uint32_t onMinutes;    // ON duration in minutes (cycle mode)
    uint32_t offMinutes;   // OFF duration in minutes (cycle mode)
    uint8_t fanIndex;      // fan to speed up on ON phase: 0 = none, 1/2 = fan, 255 = both
    uint8_t fanSpeed;      // target speed % (0..100) applied when the ON phase starts
    int16_t startTime;     // time-window mode: minutes since midnight UTC, -1 = disabled
    int16_t endTime;       // time-window mode: minutes since midnight UTC, -1 = disabled
};
#pragma pack(pop)

/**
 * @brief Load persisted schedules from NVS (EEPROM) at boot.
 *        Relays with an enabled schedule start their ON phase immediately.
 */
void relayScheduleInit();

/**
 * @brief Set (and persist) the schedule for one relay or all (RELAY_INDEX_ALL).
 *        When enabling, the relay switches ON and starts a fresh ON phase;
 *        if fanIndex is set, the fan speed is applied at every ON-phase start.
 * @param relayIndex 0..7 or RELAY_INDEX_ALL (255)
 * @param enabled true to start cycling, false to disable (relay left as-is)
 * @param onMinutes ON duration in minutes (1..1440)
 * @param offMinutes OFF duration in minutes (1..1440)
 * @param fanIndex fan to speed up on ON phase: 0 = none, 1/2 = fan, 255 = both
 * @param fanSpeed target speed % (0..100)
 * @return true if parameters valid
 */
bool relayScheduleSet(uint8_t relayIndex, bool enabled, uint32_t onMinutes, uint32_t offMinutes,
                      uint8_t fanIndex = 0, uint8_t fanSpeed = 0,
                      int startTime = -1, int endTime = -1);

/** @brief Get a copy of the stored config for one relay */
RelayScheduleConfig relayScheduleGet(uint8_t relayIndex);

/** @brief Current phase of a scheduled relay (true=ON phase) */
bool relaySchedulePhase(uint8_t relayIndex);

/**
 * @brief Non-blocking periodic scheduler - call every loop().
 *        Toggles relays between their ON and OFF phases and invokes the
 *        apply callback on every transition.
 */
void relayScheduleLoop();

/**
 * @brief Register the callback used to drive the physical relay.
 *        The callback should switch the relay hardware and (typically)
 *        publish a relays/status confirmation over MQTT.
 * @param cb function(relayIndex, turnOn)
 */
void relayScheduleSetApplyCallback(void (*cb)(uint8_t relayIndex, bool turnOn));

/**
 * @brief Register the callback used to set a fan speed when an ON phase
 *        starts for a schedule that has a fan attached (fanIndex != 0).
 * @param cb function(fanIndex 1/2/255, speedPercent 0..100)
 */
void relayScheduleSetFanSpeedCallback(void (*cb)(uint8_t fanIndex, uint8_t speedPercent));

/**
 * @brief Serialize all relay schedule configs as JSON, e.g.
 *        {"schedules":[{"relay":0,"enabled":true,"on_min":20,"off_min":20,
 *         "fan":255,"speed":75,"phase":"on"}, ...]}
 */
String relayScheduleStatusJson();

#endif // RELAY_SCHEDULE_H
