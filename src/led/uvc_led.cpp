#include "uvc_led.h"
#include "../config.h"
#include "../sensors/cover.h"
#include "Particle.h"

static volatile bool _uvcRequested = false;
static volatile bool _uvcOn = false;
static bool _coverWasClosed = false;
static unsigned long _coverClosedAt = 0;

// Runs in the timer thread: keep it short and free of logging
static void _safetyTick() {
    if (coverRead()) {
        digitalWrite(PIN_UVC_LED, LOW);
        _uvcOn = false;
        _coverWasClosed = false;
        return;
    }

    unsigned long now = millis();
    if (!_coverWasClosed) {
        _coverWasClosed = true;
        _coverClosedAt = now;
    }

    bool want = _uvcRequested && (now - _coverClosedAt >= UVC_COVER_CLOSED_DELAY_MS);
    if (want != _uvcOn) {
        digitalWrite(PIN_UVC_LED, want ? HIGH : LOW);
        _uvcOn = want;
    }
}

static Timer _safetyTimer(50, _safetyTick);

bool uvcLedInit(bool requested) {
    pinMode(PIN_UVC_LED, OUTPUT);
    digitalWrite(PIN_UVC_LED, LOW);
    _uvcOn = false;
    _uvcRequested = requested;
    _safetyTimer.start();
    return true;
}

void uvcLedSet(bool on) {
    _uvcRequested = on;
}

bool uvcLedIsRequested() {
    return _uvcRequested;
}

bool uvcLedIsOn() {
    return _uvcOn;
}
