#pragma once

#include <stddef.h>
#include <stdint.h>

struct I2CBusState {
    bool sdaBefore, sclBefore;  // line levels before recovery (true = high, idle)
    uint8_t pulses;             // clock pulses needed to release SDA
    bool sdaAfter, sclAfter;
    bool sdaPulledUp, sclPulledUp;  // still high against the internal pull-down: external pull-up is powered
};

// Frees a bus left stuck by a sensor that was interrupted mid-transfer (it holds
// SDA low): clock SCL until SDA is released, then send a STOP. Call before Wire.begin().
I2CBusState i2cBusRecover();

// Probes every 7-bit I2C address and writes a JSON summary such as
// {"i2c":["0x40","0x58"],"hdc1080":true,"sgp30":true,...} into out.
// Wire must already be started.
void i2cScan(char* out, size_t len, bool hdcOk, bool sgpOk, const I2CBusState& bus);
