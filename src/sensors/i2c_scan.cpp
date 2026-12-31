#include "i2c_scan.h"
#include "../config.h"
#include "Particle.h"
#include <cstdio>

I2CBusState i2cBusRecover() {
    I2CBusState s = {};

    // Read the lines without pulls: high means the bus pull-ups are powered and nothing holds them
    pinMode(PIN_I2C_SDA, INPUT);
    pinMode(PIN_I2C_SCL, INPUT);
    delayMicroseconds(10);
    s.sdaBefore = digitalRead(PIN_I2C_SDA) == HIGH;
    s.sclBefore = digitalRead(PIN_I2C_SCL) == HIGH;

    // Clock SCL (open-drain, so we never drive it high against anything) until SDA is released
    pinMode(PIN_I2C_SCL, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_I2C_SCL, HIGH);
    for (s.pulses = 0; s.pulses < 9 && digitalRead(PIN_I2C_SDA) == LOW; s.pulses++) {
        digitalWrite(PIN_I2C_SCL, LOW);
        delayMicroseconds(5);
        digitalWrite(PIN_I2C_SCL, HIGH);
        delayMicroseconds(5);
    }

    // STOP condition: SDA rises while SCL is high
    pinMode(PIN_I2C_SDA, OUTPUT_OPEN_DRAIN);
    digitalWrite(PIN_I2C_SDA, LOW);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SCL, HIGH);
    delayMicroseconds(5);
    digitalWrite(PIN_I2C_SDA, HIGH);
    delayMicroseconds(5);

    pinMode(PIN_I2C_SDA, INPUT);
    pinMode(PIN_I2C_SCL, INPUT);
    delayMicroseconds(10);
    s.sdaAfter = digitalRead(PIN_I2C_SDA) == HIGH;
    s.sclAfter = digitalRead(PIN_I2C_SCL) == HIGH;

    // A powered external pull-up (a few kOhm) wins over the ~40 kOhm internal pull-down
    pinMode(PIN_I2C_SDA, INPUT_PULLDOWN);
    pinMode(PIN_I2C_SCL, INPUT_PULLDOWN);
    delay(2);
    s.sdaPulledUp = digitalRead(PIN_I2C_SDA) == HIGH;
    s.sclPulledUp = digitalRead(PIN_I2C_SCL) == HIGH;
    pinMode(PIN_I2C_SDA, INPUT);
    pinMode(PIN_I2C_SCL, INPUT);
    return s;
}

void i2cScan(char* out, size_t len, bool hdcOk, bool sgpOk, const I2CBusState& bus) {
    size_t pos = snprintf(out, len, "{\"i2c\":[");
    int found = 0;
    for (uint8_t addr = 0x08; addr < 0x78 && pos < len; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) {
            pos += snprintf(out + pos, len - pos, "%s\"0x%02x\"", found ? "," : "", addr);
            found++;
        }
    }
    if (pos < len) {
        snprintf(out + pos, len - pos,
            "],\"hdc1080\":%s,\"sgp30\":%s,"
            "\"sda_before\":%u,\"scl_before\":%u,\"recovery_pulses\":%u,\"sda_after\":%u,\"scl_after\":%u,\"sda_pullup\":%u,\"scl_pullup\":%u}",
            hdcOk ? "true" : "false", sgpOk ? "true" : "false",
            bus.sdaBefore, bus.sclBefore, bus.pulses, bus.sdaAfter, bus.sclAfter, bus.sdaPulledUp, bus.sclPulledUp);
    }
}
