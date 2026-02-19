#include "config.h"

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
  // Ignore pulses that happen faster than 1ms (60,000 RPM limit)
  if (now - lastPulseTime2 > 1000) { 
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

  
  Serial.println("\nESP8266 Fan Controller Initialized");
}
void fanSpeedHandling() {
  // 1. Handle Serial Input
  if (Serial.available() > 0) {
    int speed1 = Serial.parseInt();
    int speed2 = Serial.parseInt();

    if (speed1 >= 0 && speed1 <= 100) analogWrite(pwmPin1, speed1);
    if (speed2 >= 0 && speed2 <= 100) analogWrite(pwmPin2, speed2);

      Serial.print("Target Speed: ");
      Serial.print(speed1); Serial.print("%, ");
      Serial.print(speed2); Serial.print("%, ");
      while (Serial.available()) Serial.read();

      
    }
    // Clear buffer
    while(Serial.available() > 0) Serial.read();


      // 2. Calculate RPM every 2 seconds for better stability
  if (millis() - lastMillis1 >= 2000) {
    // Disable interrupts just long enough to grab the count
    noInterrupts();
    int tp1 = pulseCount1; pulseCount1 = 0;
    interrupts();

    long rpm1 = (tp1 *30)/2;

    // Calculation: (Pulses / 2 pulses per rev) * (60 seconds / 2 seconds interval)
    // Simplified: (totalPulses * 30) / 2 -> totalPulses * 15

    Serial.print("Current RPM: ");
    Serial.println(rpm1);
    
    lastMillis1 = millis();
  }

  if (millis() - lastMillis2 >= 2000)
  {
        // Disable interrupts just long enough to grab the count
    noInterrupts();
    int tp2 = pulseCount2; pulseCount2 = 0;
    interrupts();
    long rpm2 = (tp2 * 30)/2;

    Serial.print("Current RPM: ");
    Serial.println(rpm2);
    
    lastMillis2 = millis();
    

  }
  
}
