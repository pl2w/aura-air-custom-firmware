#include "Particle.h"
#include "util/poll_timer.h"
#include "fan/fan.h"
#include "sensors/hdc1080.h"
#include "sensors/sgp30.h"
#include "sensors/cover.h"
#include "sensors/zph02.h"
#include "sensors/reading.h"
#include "mqtt/mqtt_client.h"
#include "led/uvc_led.h"
#include "ionizer/ionizer.h"
#include "control/air_control.h"
#include "sensors/i2c_scan.h"
#include "config.h"

SYSTEM_MODE(AUTOMATIC);
SYSTEM_THREAD(ENABLED);

SerialLogHandler logHandler(LOG_LEVEL_INFO);

PollTimer sensorTimer(1000);
PollTimer baselineTimer(3600000);
PollTimer diagTimer(60000);

Fan fan;
SGP30 sgp30;
MQTTClient mqttClient;
AirControl control;
ApplicationWatchdog* watchdog = nullptr;
char diagnostics[256];

void onWatchdog() {
    System.reset();
}

void onFanSpeedCommand(uint8_t speed) {
    if (speed == 0) {
        fan.setEnabled(false);
        return;
    }
    control.setManualSpeed(speed);
    fan.setEnabled(true);
    fan.setSpeed(speed);
}

void onFanPowerCommand(bool on) {
    fan.setEnabled(on);
}

void onPresetCommand(const char* preset) {
    if (control.setPresetByName(preset)) {
        fan.setEnabled(true);
    } else {
        Log.warn("Unknown preset '%s'", preset);
    }
}

void onUvcCommand(bool on) {
    control.setUvcRequested(on);
    uvcLedSet(on);
}

void onIonizerCommand(bool on) {
    ionizerSet(on);
}

void setup() {
    // Cover and UVC first: the cutoff timer is running before anything else can stall setup
    coverInit();
    control.begin();
    uvcLedInit(control.uvcRequested());

    watchdog = new ApplicationWatchdog(APP_WATCHDOG_TIMEOUT_MS, onWatchdog, 1536);

    I2CBusState bus = i2cBusRecover();
    bool hdcOk = hdc1080Init();
    bool sgpOk = sgp30.init();
    i2cScan(diagnostics, sizeof(diagnostics), hdcOk, sgpOk, bus);
    Log.info("Diagnostics: %s", diagnostics);
    zph02Init();
    ionizerInit();

    fan.init();
    fan.setSpeed(SPEED_REGULAR);

    mqttClient.onFanSpeed(onFanSpeedCommand);
    mqttClient.onFanPower(onFanPowerCommand);
    mqttClient.onPresetCommand(onPresetCommand);
    mqttClient.onUvcCommand(onUvcCommand);
    mqttClient.onIonizerCommand(onIonizerCommand);
    mqttClient.setDiagnostics(diagnostics);
    mqttClient.init();
}

void loop() {
    if (sensorTimer.ready()) {
        fan.tick();

        SensorReading r;

        r.hdc = hdc1080Read();
        if (r.hdc.valid) {
            sgp30.setHumidity(r.hdc.humidity, r.hdc.temperature);
        }

        r.sgp = sgp30.read();
        r.sgpWarmedUp = sgp30.isWarmedUp();
        r.zph = zph02Read();

        control.update(r, fan);

        r.coverOpen = coverRead();
        r.uvcOn = uvcLedIsOn();
        r.uvcRequested = uvcLedIsRequested();
        r.ionizerOn = ionizerIsOn();
        r.ionizerAvailable = ionizerIsAvailable();
        r.fanRpm = fan.getRPM();
        r.fanEnabled = fan.isEnabled();
        r.fanSpeedPct = fan.getSpeed();
        r.preset = control.presetName();
        r.autoLevel = control.autoLevel();

        if (r.hdc.valid) {
            Log.info("Temp: %.2f C, Hum: %.2f %%", r.hdc.temperature, r.hdc.humidity);
        }

        if (r.sgp.valid && r.sgpWarmedUp) {
            Log.info("eCO2: %u ppm, TVOC: %u ppb", r.sgp.eco2, r.sgp.tvoc);
        }

        Log.info("Fan RPM: %u, Cover: %s", r.fanRpm, r.coverOpen ? "open" : "closed");

        if (r.zph.valid) {
            Log.info("PM2.5: %u ug/m3", r.zph.pm25);
        }

        Log.info("Preset: %s, auto level %u, fan %u%%, UVC %s",
            r.preset, r.autoLevel, r.fanSpeedPct, r.uvcOn ? "on" : (r.uvcRequested ? "requested, held off" : "off"));

        mqttClient.publishSensors(r);
    }

    //if (baselineTimer.ready() && sgp30.isWarmedUp()) {
    //    auto baseline = sgp30.getBaseline();
    //    if (baseline.valid) {
    //        EEPROM.put(EEPROM_ADDR_MAGIC, (uint16_t)0xBEEF);
    //        EEPROM.put(EEPROM_ADDR_ECO2, baseline.eco2);
    //        EEPROM.put(EEPROM_ADDR_TVOC, baseline.tvoc);
    //        Log.info("SGP30 baseline saved: eCO2=%u TVOC=%u", baseline.eco2, baseline.tvoc);
    //    }
    //}

    if (diagTimer.ready()) {
        Log.info("Diagnostics: %s", diagnostics);
    }

    mqttClient.loop();
    watchdog->checkin();
}
