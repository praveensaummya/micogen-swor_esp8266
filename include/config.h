#ifndef CONFIG_H
#define CONFIG_H

#include <Arduino.h>

// --- ESP8266 RELAY CONTROLLER CONFIGURATION ---

// --- PCF8574 I2C RELAY EXPANDER CONFIGURATION ---
// I2C Address of the PCF8574 relay board
#define PCF8574_I2C_ADDRESS 0x27

// ESP8266 I2C pins for communication with PCF8574
#define PCF8574_SDA_PIN D2  // GPIO4
#define PCF8574_SCL_PIN D1  // GPIO5

// Motor contoller pins
#define pwmPin1 12    // D6 on NodeMCU
#define tachPin1 14     // D5 on NodeMCU
#define pwmPin2 13    // D7 on NodeMCU
#define tachPin2 2     // D4 on NodeMCU


// Relay active state: true = active LOW (LOW = ON), false = active HIGH (HIGH = ON)
// Most relay boards use active LOW logic
#define RELAY_ACTIVE_LOW true

// --- TIMEZONE CONFIGURATION ---
// Timezone offset in seconds (GMT+5:30 for Sri Lanka = 5.5 hours = 19800 seconds)
// Sri Lanka is UTC+5:30
const long RTC_TIMEZONE_OFFSET_SECONDS = 19800;  // 5.5 hours * 3600 seconds/hour

// Maximum number of ESP-NOW peers
#define ESPNOW_MAX_PEERS 20

// --- DATA PROCESSING CONFIGURATION ---
const unsigned long DATA_TIMEOUT_MS = 60000; // 1 minute timeout for no data
const unsigned long SERIAL_STATUS_INTERVAL = 30000; // Status update every 30 seconds

// --- Relay Chack time delay setting 
extern unsigned long lastTimerCheck;
#define  TIMER_CHECK_INTERVAL 10000 
//10s delay to each chack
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


// --- ESP8266 RELAY CONTROLLER MAC ADDRESS ---
// MAC address of the main ESP32 controller
// Replace with actual MAC address after first run (check serial output)
static const uint8_t CONTROLLER_MAC_ARRAY[6] = {0x68, 0x25, 0xDD, 0x33, 0xA0, 0xC4};

// Helper function to get controller MAC address pointer
inline const uint8_t* getControllerMacAddress() {
    return CONTROLLER_MAC_ARRAY;
}

#endif
