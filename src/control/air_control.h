#pragma once

#include <stdint.h>
#include "../sensors/reading.h"

class Fan;

enum class Preset : uint8_t { Auto = 0, Quiet = 1, Regular = 2, Turbo = 3, Manual = 4 };

// Picks the fan speed on the device itself, so Auto keeps working without
// Wi-Fi or MQTT. The preset, manual speed and UVC choice are kept in EEPROM
// and restored at power-up (Auto by default).
class AirControl {
public:
    void begin();
    void update(const SensorReading& r, Fan& fan);

    bool setPresetByName(const char* name);
    void setPreset(Preset p);
    void setManualSpeed(uint8_t pct);
    void setUvcRequested(bool on);

    Preset preset() const { return _preset; }
    const char* presetName() const;  // "None" for a manual speed, as HA expects
    uint8_t autoLevel() const { return _level; }
    bool uvcRequested() const { return _uvcRequested; }

private:
    uint8_t _targetSpeed() const;
    void _updateAutoLevel(const SensorReading& r);
    void _save();

    Preset _preset = Preset::Auto;
    uint8_t _manualSpeed = 50;
    bool _uvcRequested = false;

    uint8_t _level = 1;  // 0 Quiet, 1 Regular, 2 High, 3 Turbo
    bool _pmSeen = false, _tvocSeen = false;
    float _pm = 0, _tvoc = 0;
    uint8_t _stepUpCount = 0;
    uint8_t _stepUpLevel = 0;
    unsigned long _stepDownSince = 0;
    bool _stepDownPending = false;
};
