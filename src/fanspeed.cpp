#include "../include/config.h"
#include "../include/fanspeed.h"
#include "../include/nvs_config.h"

// Fan speed variables - defined here
volatile int targetFanSpeed1 = 10;
volatile int targetFanSpeed2 = 10;
long currentRpm1 = 0;
long currentRpm2 = 0;

volatile int pulseCount1 = 0;
volatile unsigned long lastPulseTime1 = 0;
unsigned long lastMillis1 = 0;

volatile int pulseCount2 = 0;
volatile unsigned long lastPulseTime2 = 0;
unsigned long lastMillis2 = 0;

// Interrupt with Debounce Logic
void IRAM_ATTR countPulse1() {
  unsigned long now = micros();
  // Ignore pulses that happen faster than 1ms (60,000 RPM limit)
  if (now - lastPulseTime1 > 1000) { 
    pulseCount1++;
    lastPulseTime1 = now;
  }
}


// Interrupt with Debounce Logic
void IRAM_ATTR countPulse2() {
  unsigned long now = micros();
  // Stronger debounce for D8 (GPIO15) which is noise-prone
  if (now - lastPulseTime2 > 2000) { 
    pulseCount2++;
    lastPulseTime2 = now;
  }
}

void fanSpeedint() {
  
  pinMode(pwmPin1, OUTPUT);
  pinMode(tachPin1, INPUT_PULLUP);
  pinMode(pwmPin2, OUTPUT);
  pinMode(tachPin2, INPUT_PULLUP);

  // Set PWM frequency to 25kHz (PC Fan Standard)
  analogWriteFreq(25000);
  analogWriteRange(100); 

  attachInterrupt(digitalPinToInterrupt(tachPin1), countPulse1, FALLING);
  attachInterrupt(digitalPinToInterrupt(tachPin2), countPulse2, FALLING);

  // Restore last dashboard/MQTT-configured speeds from NVS so fans come back
  // at the same speed after a power cycle instead of a hardcoded default
  uint8_t saved1 = 0, saved2 = 0;
  if (NvsConfig::loadFanSpeeds(saved1, saved2)) {
    targetFanSpeed1 = saved1;
    targetFanSpeed2 = saved2;
    Serial.printf("Fan speeds restored from NVS: fan1=%u%% fan2=%u%%\n", saved1, saved2);
  } else {
    Serial.println("No saved fan speeds in NVS - using defaults (10%/10%)");
  }
  analogWrite(pwmPin1, targetFanSpeed1);
  analogWrite(pwmPin2, targetFanSpeed2);

  Serial.println("\nESP8266 Fan Controller Initialized");
}

void handleFanSpeedCommand(uint8_t fanIndex, uint8_t speed){
  if (fanIndex == 1 || fanIndex == 255)
  {
    targetFanSpeed1 = constrain (speed,0,100);
    analogWrite(pwmPin1,targetFanSpeed1);
    Serial.printf("Fan1 set speed to :%d%%\n" , targetFanSpeed1);
  }
  if (fanIndex == 2 || fanIndex == 255)
  {
    targetFanSpeed2 = constrain (speed , 0 ,100);
    analogWrite(pwmPin2,targetFanSpeed2);
    Serial.printf("Fan2 set speed to :%d%%\n " , targetFanSpeed2);
  }


  // Persist so the speed survives power loss / reboot (dashboard config)
  NvsConfig::saveFanSpeeds((uint8_t)targetFanSpeed1, (uint8_t)targetFanSpeed2);
}
void fanSpeedHandling() {
  // 1. Handle Serial Input (unified through handleFanSpeedCommand so
  //    serial-configured speeds are persisted to NVS too). Non-blocking:
  //    accumulate until a newline, then parse once.
  static char serialBuf[32];
  static uint8_t serialLen = 0;
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialLen > 0) {
        serialBuf[serialLen] = '\0';
        int speed1 = -1, speed2 = -1;
        if (sscanf(serialBuf, "%d %d", &speed1, &speed2) >= 1) {
          if (speed1 >= 0 && speed1 <= 100) handleFanSpeedCommand(1, (uint8_t)speed1);
          if (speed2 >= 0 && speed2 <= 100) handleFanSpeedCommand(2, (uint8_t)speed2);
          Serial.printf("Target Speed: %d%%, %d%%\n", speed1, speed2);
        }
        serialLen = 0;
      }
    } else if (serialLen < sizeof(serialBuf) - 1) {
      serialBuf[serialLen++] = c;
    }
  }


      // 2. Calculate RPM every 2 seconds for better stability
  if (millis() - lastMillis1 >= 2000) {
    // Disable interrupts just long enough to grab the count
    noInterrupts();
    int tp1 = pulseCount1; pulseCount1 = 0;
    interrupts();

    long rpm1 = (tp1 *30)/2;
    currentRpm1 = rpm1;

    // Calculation: (Pulses / 2 pulses per rev) * (60 seconds / 2 seconds interval)
    // Simplified: (totalPulses * 30) / 2 -> totalPulses * 15

    Serial.print("Fan1 RPM: ");
    Serial.println(currentRpm1);
    
    lastMillis1 = millis();
  }

  if (millis() - lastMillis2 >= 2000)
  {
        // Disable interrupts just long enough to grab the count
    noInterrupts();
    int tp2 = pulseCount2; pulseCount2 = 0;
    interrupts();
    long rpm2 = (tp2 * 30)/2;
    if (rpm2 > 6000) rpm2 = 0; // reject noise spikes
    currentRpm2 = rpm2;

    Serial.print("Fan2 RPM: ");
    Serial.println(currentRpm2);
    
    lastMillis2 = millis();
    

  }
  
  // Safety: if a fan is spinning (relay on) but no PWM target set, limit to 10%.
  // Require sustained high RPM to avoid noise-induced false triggers.
  static uint8_t highRpmCount1 = 0;
  static uint8_t highRpmCount2 = 0;
  if (currentRpm1 > 50 && targetFanSpeed1 == 0) {
    if (++highRpmCount1 >= 3) {
      handleFanSpeedCommand(1, 10);
      highRpmCount1 = 0;
    }
  } else {
    highRpmCount1 = 0;
  }
  if (currentRpm2 > 50 && targetFanSpeed2 == 0) {
    if (++highRpmCount2 >= 3) {
      handleFanSpeedCommand(2, 10);
      highRpmCount2 = 0;
    }
  } else {
    highRpmCount2 = 0;
  }
}
