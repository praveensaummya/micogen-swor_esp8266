#ifndef FANSPEED_H
#define FANSPEED_H

void fanSpeedint();
void fanSpeedHandling();

extern volatile int targetFanSpeed1;
extern volatile int targetFanSpeed2;
extern long currentRpm1;
extern long currentRpm2;

void handleFanSpeedCommand(uint8_t fanIndex, uint8_t speed);

#endif
