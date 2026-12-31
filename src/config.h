#pragma once

#include "Particle.h"
#include "secrets.h"

const uint8_t PIN_I2C_SDA    = D0;
const uint8_t PIN_I2C_SCL    = D1;
const uint8_t PIN_CO_SENSOR  = A2;
const uint8_t PIN_IONIZER    = D2;  // see docs/pinout.md: probed at boot before driving it
const uint8_t PIN_UVC_LED    = 25;
const uint8_t PIN_COVER_SW   = 28;
const uint8_t PIN_FAN_PWM    = 24;
const uint8_t PIN_FAN_FG     = 27;
// ZPH02 is read through Serial1, which is the P1's RX/TX pins, not D2/D3

const uint8_t HDC1080_ADDR   = 0x40;
const uint8_t SGP30_ADDR     = 0x58;

const uint16_t EEPROM_ADDR_MAGIC    = 0;
const uint16_t EEPROM_ADDR_ECO2     = 2;
const uint16_t EEPROM_ADDR_TVOC     = 4;
const uint16_t EEPROM_ADDR_SETTINGS = 16;

// Preset fan speeds (percent)
const uint8_t SPEED_QUIET   = 25;
const uint8_t SPEED_REGULAR = 50;
const uint8_t SPEED_HIGH    = 75;   // auto mode only
const uint8_t SPEED_TURBO   = 100;

// Auto mode: a reading at or above a threshold steps the fan up one level
// (Quiet -> Regular -> High -> Turbo). PM2.5 follows the US EPA AQI breakpoints,
// TVOC the usual SGP30 indoor air bands.
const float AUTO_PM25_THRESHOLDS[3] = { 12.0f, 35.5f, 55.5f };     // ug/m3
const float AUTO_TVOC_THRESHOLDS[3] = { 220.0f, 660.0f, 2200.0f }; // ppb
const uint8_t AUTO_STEP_UP_READINGS = 3;      // consecutive 1 s readings needed to step up
const float AUTO_STEP_DOWN_MARGIN   = 0.8f;    // must fall below 80% of a threshold to step down
const unsigned long AUTO_STEP_DOWN_HOLD_MS = 60000;

// UVC stays off until the cover has been closed this long
const unsigned long UVC_COVER_CLOSED_DELAY_MS = 2000;

const unsigned long MQTT_RETRY_INTERVAL_MS = 30000;
const unsigned long APP_WATCHDOG_TIMEOUT_MS = 90000;

#define MQTT_BROKER   SECRET_MQTT_BROKER
#define MQTT_PORT     SECRET_MQTT_PORT
#define MQTT_USERNAME SECRET_MQTT_USERNAME
#define MQTT_PASSWORD SECRET_MQTT_PASSWORD
