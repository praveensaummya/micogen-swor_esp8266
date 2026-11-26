#include "nvs_config.h"
#include <EEPROM.h>

namespace NvsConfig {

static const uint32_t SCHED_MAGIC = 0x524C5354UL;   // 'RLST'
static const uint8_t  SCHED_VERSION = 3;
static const uint32_t FANS_MAGIC = 0x46414E53UL;    // 'FANS'
static const uint8_t  FANS_VERSION = 1;
static const int EEPROM_REGION_SIZE = 256;

// Section A: schedules
static const int OFF_SCHED_MAGIC = 0;
static const int OFF_SCHED_VER = 4;
static const int OFF_SCHED_DATA = 5;                // RelayScheduleConfig[8], packed
static const uint16_t OFF_SCHED_CRC = 127;

// Section B: fan speeds
static const int OFF_FANS_MAGIC = 100;
static const int OFF_FANS_VER = 104;
static const int OFF_FANS_F1 = 105;
static const int OFF_FANS_F2 = 106;
static const uint16_t OFF_FANS_CRC = 107;

static bool regionInitialized = false;

static uint8_t crc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0;
    while (len--) {
        uint8_t byte = *data++;
        for (uint8_t bit = 0; bit < 8; bit++) {
            uint8_t mix = (crc ^ byte) & 0x01;
            crc >>= 1;
            if (mix) crc ^= 0x8C;
            byte >>= 1;
        }
    }
    return crc;
}

void begin() {
    if (!regionInitialized) {
        EEPROM.begin(EEPROM_REGION_SIZE);
        regionInitialized = true;
    }
}

bool saveSchedules(const RelayScheduleConfig* schedules) {
    begin();
    EEPROM.put(OFF_SCHED_MAGIC, SCHED_MAGIC);
    EEPROM.put(OFF_SCHED_VER, SCHED_VERSION);
    EEPROM.put(OFF_SCHED_DATA, schedules);
    uint8_t crc = crc8(reinterpret_cast<const uint8_t*>(schedules),
                       sizeof(RelayScheduleConfig) * MAX_RELAYS);
    EEPROM.write(OFF_SCHED_CRC, crc);
    return EEPROM.commit();
}

bool loadSchedules(RelayScheduleConfig* schedules) {
    begin();
    uint32_t magic = 0;
    uint8_t version = 0;
    EEPROM.get(OFF_SCHED_MAGIC, magic);
    EEPROM.get(OFF_SCHED_VER, version);
    if (magic != SCHED_MAGIC || version != SCHED_VERSION) {
        return false;
    }
    EEPROM.get(OFF_SCHED_DATA, schedules);
    uint8_t storedCrc = EEPROM.read(OFF_SCHED_CRC);
    uint8_t calcCrc = crc8(reinterpret_cast<const uint8_t*>(schedules),
                           sizeof(RelayScheduleConfig) * MAX_RELAYS);
    return storedCrc == calcCrc;
}

bool saveFanSpeeds(uint8_t fan1Percent, uint8_t fan2Percent) {
    begin();
    EEPROM.put(OFF_FANS_MAGIC, FANS_MAGIC);
    EEPROM.put(OFF_FANS_VER, FANS_VERSION);
    EEPROM.write(OFF_FANS_F1, constrain(fan1Percent, 0, 100));
    EEPROM.write(OFF_FANS_F2, constrain(fan2Percent, 0, 100));
    uint8_t blob[2] = {(uint8_t)constrain(fan1Percent, 0, 100),
                       (uint8_t)constrain(fan2Percent, 0, 100)};
    EEPROM.write(OFF_FANS_CRC, crc8(blob, sizeof(blob)));
    return EEPROM.commit();
}

bool loadFanSpeeds(uint8_t& fan1Percent, uint8_t& fan2Percent) {
    begin();
    uint32_t magic = 0;
    uint8_t version = 0;
    EEPROM.get(OFF_FANS_MAGIC, magic);
    EEPROM.get(OFF_FANS_VER, version);
    if (magic != FANS_MAGIC || version != FANS_VERSION) {
        return false;
    }
    uint8_t f1 = EEPROM.read(OFF_FANS_F1);
    uint8_t f2 = EEPROM.read(OFF_FANS_F2);
    uint8_t storedCrc = EEPROM.read(OFF_FANS_CRC);
    uint8_t blob[2] = {f1, f2};
    if (storedCrc != crc8(blob, sizeof(blob))) {
        return false;
    }
    fan1Percent = f1;
    fan2Percent = f2;
    return true;
}

} // namespace NvsConfig
