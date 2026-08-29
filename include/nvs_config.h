#ifndef NVS_CONFIG_H
#define NVS_CONFIG_H

#include <Arduino.h>
#include "relay_schedule.h"

/**
 * @brief Single owner of the ESP8266's NVS (EEPROM-emulated flash) region.
 *
 * Everything the dashboard configures remotely is persisted here so the
 * actuator node keeps working autonomously across power loss:
 *   - Section A: per-relay periodic schedules (magic 'RLST')
 *   - Section B: last fan speeds          (magic 'FANS')
 *
 * Layout (EEPROM region = 256 bytes):
 *   0..3   'RLST' magic        5..92   RelayScheduleConfig[8] (packed)
 *   4      version             127     CRC8(schedules)
 *   100..103 'FANS' magic      105/106 fan1/fan2 target %
 *   104    version             107     CRC8(fan targets)
 */
namespace NvsConfig {

    /** @brief Initialize the EEPROM region (idempotent) */
    void begin();

    /** @brief Save the schedule array; returns commit success */
    bool saveSchedules(const RelayScheduleConfig* schedules);

    /**
     * @brief Load the schedule array.
     * @return true if a valid magic+version+CRC record was found
     */
    bool loadSchedules(RelayScheduleConfig* schedules);

    /** @brief Save both fan target speeds (%); returns commit success */
    bool saveFanSpeeds(uint8_t fan1Percent, uint8_t fan2Percent);

    /** @brief Load fan target speeds. @return true if a valid record was found */
    bool loadFanSpeeds(uint8_t& fan1Percent, uint8_t& fan2Percent);

} // namespace NvsConfig

#endif // NVS_CONFIG_H
