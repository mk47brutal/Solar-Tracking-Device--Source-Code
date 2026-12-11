#pragma once
// Wiring. See docs/wiring.md. Analog inputs are on ADC1 only (ADC2 is unusable while Wi-Fi is on).
#include "tracker.h"

// Servos on LEDC PWM (signal wire only; power servos from a separate 5 V supply, common GND).
constexpr int kPanServoPin = 18;
constexpr int kTiltServoPin = 19;

// Panel sensing.
constexpr int kPanelVoltagePin = 34;  // ADC1_CH6, via divider
constexpr int kPanelCurrentPin = 35;  // ADC1_CH7, via current-sense amp

// Four LDRs, each in a divider: LDR from 3.3 V to the pin, 10 kΩ from the pin to GND.
// Board labels: SP = GPIO36, SN = GPIO39.
constexpr int kLdrPins[4] = {
    32,  // [TopLeft]     ADC1_CH4
    33,  // [TopRight]    ADC1_CH5
    36,  // [BottomLeft]  ADC1_CH0 (SP)
    39,  // [BottomRight] ADC1_CH3 (SN)
};

// MPU6050 gyro/accelerometer on I2C (VCC 3.3 V, AD0 to GND for address 0x68).
constexpr int kI2cSda = 21;
constexpr int kI2cScl = 22;

// Sun tracking tuning. Flip invertPan / invertTilt if the panel turns away from the light;
// set brightIsHigh = false if the LDR and resistor are swapped in the divider.
inline constexpr TrackerConfig kTracker{};
// Auto mode moves slower than the joystick so tracking is smooth.
constexpr float kAutoDegPerSec = 15.f;
