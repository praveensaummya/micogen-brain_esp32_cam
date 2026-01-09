#include "config.h"
#include <DHT.h>
#include <OneWire.h>
#include <DallasTemperature.h>
#include <LiquidCrystal_I2C.h>
#include <AHTxx.h>

//ENS160+AHT21 sensor (dual sensor in one board)
AHTxx aht20(AHTXX_ADDRESS_X38, AHT2x_SENSOR);

//DHT sensor (keeping DHT22 for comparison)
DHT dht22(DHT22_GPIO_PIN, DHTTYPE_22);
//DS18B20 sensor
OneWire oneWire(ONE_WIRE_BUS);
DallasTemperature ds18b20_sensor(&oneWire);

//LCD display
LiquidCrystal_I2C lcd(LCD_ADDRESS, LCD_COLS, LCD_ROW);
