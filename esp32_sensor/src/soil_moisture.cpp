#include "config.h"

int readSoilMoistureData() {
  int rawValue = analogRead(SOIL_MOISTURE_PIN);

  // Notice the order: DRY (high raw, low moisture) -> WET (low raw, high moisture)

  int moisturePercentage = map(
    rawValue,
    DRY_CALIBRATION_VALUE,
    WET_CALIBRATION_VALUE,
    0,
    100
  );

  // Clamp the value: prevents readings outside the calibrated range from displaying
  // values like -5% or 110%.

  if (moisturePercentage > 100) { // Set max to 100%
    moisturePercentage = 100;
  }
  if (moisturePercentage < 0) { // Set min to 0%
    moisturePercentage = 0;
  }

  return moisturePercentage;
}
