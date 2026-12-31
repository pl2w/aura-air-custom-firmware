#pragma once

#include <stdint.h>

// D2 is listed for both the ionizer and the ZPH02, so ionizerInit() first
// listens on it with a pull-down. If something else is driving the line high
// (a UART idles high), the pin is left as an input and the ionizer disabled.
bool ionizerInit();
void ionizerSet(bool on);
bool ionizerIsOn();
bool ionizerIsAvailable();
