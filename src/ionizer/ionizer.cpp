#include "ionizer.h"
#include "../config.h"
#include "Particle.h"

static const unsigned long PROBE_MS = 1500;  // ZPH02 sends a packet every second

static bool _ionizerOn = false;
static bool _available = false;

bool ionizerInit() {
    _ionizerOn = false;

    pinMode(PIN_IONIZER, INPUT_PULLDOWN);
    delay(5);

    uint32_t samples = 0, high = 0, edges = 0;
    int last = digitalRead(PIN_IONIZER);
    unsigned long start = millis();
    while (millis() - start < PROBE_MS) {
        int v = digitalRead(PIN_IONIZER);
        if (v == HIGH) high++;
        if (v != last) edges++;
        last = v;
        samples++;
        delayMicroseconds(50);
    }

    _available = high * 20 < samples && edges < 4;
    Log.info("Ionizer probe on D2: %lu/%lu high, %lu edges -> %s",
        high, samples, edges, _available ? "free, ionizer enabled" : "driven by something else, ionizer disabled");

    if (!_available) return false;

    pinMode(PIN_IONIZER, OUTPUT);
    digitalWrite(PIN_IONIZER, LOW);
    return true;
}

void ionizerSet(bool on) {
    if (!_available) return;
    _ionizerOn = on;
    digitalWrite(PIN_IONIZER, on ? HIGH : LOW);
}

bool ionizerIsOn() {
    return _ionizerOn;
}

bool ionizerIsAvailable() {
    return _available;
}
