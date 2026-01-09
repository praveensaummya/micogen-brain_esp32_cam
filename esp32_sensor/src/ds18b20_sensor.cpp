#include <OneWire.h>
#include <DallasTemperature.h>
#include <Arduino.h>

extern OneWire oneWire;
extern DallasTemperature ds18b20_sensor;

float readDs18B20Data(bool isSetup) {
  if (isSetup) {
    ds18b20_sensor.begin();
    return 0.0;
  }

  ds18b20_sensor.requestTemperatures();
  float tempC = ds18b20_sensor.getTempCByIndex(0);

  if (tempC != DEVICE_DISCONNECTED_C) {
    return tempC;
  } else {
    return -999.0; // Error value
  }
}