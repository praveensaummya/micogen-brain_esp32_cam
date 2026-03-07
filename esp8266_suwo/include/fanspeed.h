#ifndef FANSPEED_H
#define FANSPEED_H

void fanSpeedint();
void fanSpeedHandling();

volatile int targetFanSpeed1=50;
volatile int targetFanSpeed2=50;
long currentRpm1 = 0;
long currentRpm2 = 0;

void handleFanSpeedCommand(uint8_t fanIndex, uint8_t speed);

#endif
