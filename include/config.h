#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- ESP8266 RELAY CONTROLLER CONFIGURATION ---

// Maximum number of ESP-NOW peers
#define ESPNOW_MAX_PEERS 20

// --- DATA PROCESSING CONFIGURATION ---
const unsigned long DATA_TIMEOUT_MS = 60000; // 1 minute timeout for no data
const unsigned long SERIAL_STATUS_INTERVAL = 30000; // Status update every 30 seconds

// --- SENSOR DATA VALIDATION RANGES ---
const float TEMP_MIN = -40.0;
const float TEMP_MAX = 85.0;
const float HUMIDITY_MIN = 0.0;
const float HUMIDITY_MAX = 100.0;
const float SOIL_MIN = 0.0;
const float SOIL_MAX = 100.0;
const float LDR_LIGHT_MIN = 0.0;
const float LDR_LIGHT_MAX = 100.0;
const int LDR_RAW_MIN = 0;
const int LDR_RAW_MAX = 4095;
const int LDR_DIGITAL_MIN = 0;
const int LDR_DIGITAL_MAX = 1;

// --- OPTIMAL GROWING CONDITIONS ---
const float OPTIMAL_TEMP_MIN = 18.0;
const float OPTIMAL_TEMP_MAX = 24.0;
const float OPTIMAL_HUMIDITY_MIN = 60.0;
const float OPTIMAL_HUMIDITY_MAX = 80.0;
const float OPTIMAL_SOIL_MIN = 40.0;
const float OPTIMAL_SOIL_MAX = 70.0;

// --- ESPNOW DATA STRUCTURE SIZE ---
const size_t ESPNOW_DATA_SIZE = sizeof(RelayCommand);

// --- ESP8266 RELAY CONTROLLER MAC ADDRESS ---
// MAC address of the main ESP32 controller
// Replace with actual MAC address after first run (check serial output)
static const uint8_t CONTROLLER_MAC_ARRAY[6] = {0x68, 0x25, 0xDD, 0x33, 0xA0, 0xC4};

// Helper function to get controller MAC address pointer
inline const uint8_t* getControllerMacAddress() {
    return CONTROLLER_MAC_ARRAY;
}

#endif
