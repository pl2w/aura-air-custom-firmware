#pragma once

#include <stdint.h>

// The UVC pin is only ever driven by a 50 ms software timer, which runs in its
// own thread: the LEDs go off as soon as the cover opens, even if loop() is
// stuck or there is no Wi-Fi/MQTT. uvcLedSet() only records what was asked for.
bool uvcLedInit(bool requested);
void uvcLedSet(bool on);
bool uvcLedIsRequested();
bool uvcLedIsOn();
