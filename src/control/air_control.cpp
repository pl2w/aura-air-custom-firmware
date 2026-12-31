#include "air_control.h"
#include "../config.h"
#include "../fan/fan.h"
#include "Particle.h"
#include <string.h>

static const uint8_t SETTINGS_MAGIC = 0xA7;
static const uint8_t LEVEL_SPEEDS[4] = { SPEED_QUIET, SPEED_REGULAR, SPEED_HIGH, SPEED_TURBO };
static const char* const PRESET_NAMES[] = { "Auto", "Quiet", "Regular", "Turbo" };
static const float EMA_ALPHA = 0.2f;

struct StoredSettings {
    uint8_t magic;
    uint8_t preset;
    uint8_t manualSpeed;
    uint8_t uvc;
};

static uint8_t _levelFor(float value, const float thresholds[3], float scale) {
    uint8_t level = 0;
    for (int i = 0; i < 3; i++) {
        if (value >= thresholds[i] * scale) level = i + 1;
    }
    return level;
}

void AirControl::begin() {
    StoredSettings s;
    EEPROM.get(EEPROM_ADDR_SETTINGS, s);
    if (s.magic == SETTINGS_MAGIC && s.preset <= (uint8_t)Preset::Manual && s.manualSpeed <= 100) {
        _preset = (Preset)s.preset;
        _manualSpeed = s.manualSpeed;
        _uvcRequested = s.uvc == 1;
        Log.info("Settings restored: preset=%s manual=%u uvc=%u", presetName(), _manualSpeed, _uvcRequested);
    } else {
        Log.info("No saved settings, starting in Auto");
    }
}

void AirControl::_save() {
    StoredSettings s = { SETTINGS_MAGIC, (uint8_t)_preset, _manualSpeed, (uint8_t)(_uvcRequested ? 1 : 0) };
    StoredSettings old;
    EEPROM.get(EEPROM_ADDR_SETTINGS, old);
    if (memcmp(&s, &old, sizeof(s)) != 0) {
        EEPROM.put(EEPROM_ADDR_SETTINGS, s);
    }
}

const char* AirControl::presetName() const {
    return _preset == Preset::Manual ? "None" : PRESET_NAMES[(uint8_t)_preset];
}

bool AirControl::setPresetByName(const char* name) {
    for (uint8_t i = 0; i < 4; i++) {
        if (strcasecmp(name, PRESET_NAMES[i]) == 0) {
            setPreset((Preset)i);
            return true;
        }
    }
    return false;
}

void AirControl::setPreset(Preset p) {
    _preset = p;
    _save();
}

void AirControl::setManualSpeed(uint8_t pct) {
    _preset = Preset::Manual;
    _manualSpeed = pct > 100 ? 100 : pct;
    _save();
}

void AirControl::setUvcRequested(bool on) {
    _uvcRequested = on;
    _save();
}

void AirControl::_updateAutoLevel(const SensorReading& r) {
    if (r.zph.valid) {
        _pm = _pmSeen ? _pm + EMA_ALPHA * (r.zph.pm25 - _pm) : r.zph.pm25;
        _pmSeen = true;
    }
    if (r.sgp.valid && r.sgpWarmedUp) {
        _tvoc = _tvocSeen ? _tvoc + EMA_ALPHA * (r.sgp.tvoc - _tvoc) : r.sgp.tvoc;
        _tvocSeen = true;
    }
    if (!_pmSeen && !_tvocSeen) return;  // no air quality data yet: hold the current level

    // Stepping up uses this second's raw readings: the smoothed values would
    // spread one glitchy sample over several seconds and defeat the confirmation
    uint8_t up = 0;
    if (r.zph.valid) {
        up = max(up, _levelFor(r.zph.pm25, AUTO_PM25_THRESHOLDS, 1.0f));
    }
    if (r.sgp.valid && r.sgpWarmedUp) {
        up = max(up, _levelFor(r.sgp.tvoc, AUTO_TVOC_THRESHOLDS, 1.0f));
    }

    // Step up quickly, but only to a level the last few readings all agree on
    if (up > _level) {
        _stepDownPending = false;
        _stepUpLevel = _stepUpCount == 0 ? up : min(_stepUpLevel, up);
        if (++_stepUpCount >= AUTO_STEP_UP_READINGS) {
            _level = _stepUpLevel;
            _stepUpCount = 0;
        }
        return;
    }
    _stepUpCount = 0;

    // Stepping down uses the smoothed values, so one noisy reading doesn't restart the hold
    uint8_t down = 0;
    if (_pmSeen) {
        down = max(down, _levelFor(_pm, AUTO_PM25_THRESHOLDS, AUTO_STEP_DOWN_MARGIN));
    }
    if (_tvocSeen) {
        down = max(down, _levelFor(_tvoc, AUTO_TVOC_THRESHOLDS, AUTO_STEP_DOWN_MARGIN));
    }

    // Step down one level at a time, only after the air has stayed cleaner for a while
    if (down < _level) {
        unsigned long now = millis();
        if (!_stepDownPending) {
            _stepDownPending = true;
            _stepDownSince = now;
        } else if (now - _stepDownSince >= AUTO_STEP_DOWN_HOLD_MS) {
            _level--;
            _stepDownSince = now;
        }
    } else {
        _stepDownPending = false;
    }
}

uint8_t AirControl::_targetSpeed() const {
    switch (_preset) {
        case Preset::Quiet:   return SPEED_QUIET;
        case Preset::Regular: return SPEED_REGULAR;
        case Preset::Turbo:   return SPEED_TURBO;
        case Preset::Manual:  return _manualSpeed;
        case Preset::Auto:
        default:              return LEVEL_SPEEDS[_level];
    }
}

void AirControl::update(const SensorReading& r, Fan& fan) {
    _updateAutoLevel(r);

    uint8_t target = _targetSpeed();
    if (fan.isEnabled() && fan.getSpeed() != target) {
        fan.setSpeed(target);
    }
}
