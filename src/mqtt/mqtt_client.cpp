#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../config.h"
#include "MQTT.h"
#include "mqtt_client.h"
#include "../sensors/reading.h"
#include "Particle.h"

static const char* const AVAILABILITY_TOPIC = "aura/status";
static const char* const HA_STATUS_TOPIC = "homeassistant/status";

static void _onMessage(char* topic, uint8_t* payload, unsigned int length);
static MQTT _client(MQTT_BROKER, MQTT_PORT, 1024, _onMessage);
static bool _discoveryRequested = false;

void MQTTClient::init() {
    _connect();
}

void MQTTClient::loop() {
    if (_client.isConnected()) {
        _client.loop();
        if (_discoveryRequested) {
            _discoveryRequested = false;
            _publishDiscovery();
        }
    } else {
        _connect();
    }
}

void MQTTClient::publish(const char* topic, const char* payload) {
    if (_client.isConnected()) {
        _client.publish(topic, payload);
    }
}

// Missing readings are sent as JSON null so Home Assistant shows them as unknown
static const char* _float(char* buf, size_t len, bool valid, float v) {
    if (!valid) return "null";
    snprintf(buf, len, "%.2f", v);
    return buf;
}

static const char* _uint(char* buf, size_t len, bool valid, unsigned v) {
    if (!valid) return "null";
    snprintf(buf, len, "%u", v);
    return buf;
}

void MQTTClient::setDiagnostics(const char* json) {
    _diagnostics = json;
}

void MQTTClient::publishSensors(const SensorReading& r) {
    if (!_client.isConnected()) return;

    char temp[16], hum[16], eco2[8], tvoc[8], pm25[8];
    char payload[512];
    snprintf(payload, sizeof(payload),
        "{"
        "\"temperature\":%s,"
        "\"humidity\":%s,"
        "\"eco2\":%s,"
        "\"tvoc\":%s,"
        "\"fan_rpm\":%u,"
        "\"fan_speed\":%u,"
        "\"fan_state\":\"%s\","
        "\"preset\":\"%s\","
        "\"auto_level\":%u,"
        "\"cover_open\":%s,"
        "\"uvc\":\"%s\","
        "\"uvc_active\":%s,"
        "\"ionizer\":\"%s\","
        "\"ionizer_available\":%s,"
        "\"pm25\":%s"
        "}",
        _float(temp, sizeof(temp), r.hdc.valid, r.hdc.temperature),
        _float(hum, sizeof(hum), r.hdc.valid, r.hdc.humidity),
        _uint(eco2, sizeof(eco2), r.sgp.valid, r.sgp.eco2),
        _uint(tvoc, sizeof(tvoc), r.sgp.valid, r.sgp.tvoc),
        r.fanRpm,
        r.fanSpeedPct,
        r.fanEnabled && r.fanSpeedPct > 0 ? "ON" : "OFF",
        r.preset,
        r.autoLevel,
        r.coverOpen  ? "true" : "false",
        r.uvcRequested ? "ON" : "OFF",
        r.uvcOn      ? "true" : "false",
        r.ionizerOn  ? "ON"   : "OFF",
        r.ionizerAvailable ? "true" : "false",
        _uint(pm25, sizeof(pm25), r.zph.valid, r.zph.pm25));

    _client.publish("aura/sensors", payload);
}

void MQTTClient::_connect() {
    if (!WiFi.ready()) {
        return;
    }

    // connect() blocks for up to the keepalive time when the broker is down,
    // so don't retry on every loop() or the fan control would stall
    unsigned long now = millis();
    if (_attempted && now - _lastAttempt < MQTT_RETRY_INTERVAL_MS) {
        return;
    }
    _attempted = true;
    _lastAttempt = now;

    String id = System.deviceID();
    Log.info("MQTT connecting to %s:%d as '%s' with id '%s'",
        MQTT_BROKER, MQTT_PORT, MQTT_USERNAME, id.c_str());

    if (_client.connect(id.c_str(), MQTT_USERNAME, MQTT_PASSWORD,
            AVAILABILITY_TOPIC, MQTT::QOS0, 1, "offline", true)) {
        Log.info("MQTT connected");
        _client.publish(AVAILABILITY_TOPIC, "online", true);
        _client.subscribe("aura/command/fan_speed");
        _client.subscribe("aura/command/fan_power");
        _client.subscribe("aura/command/preset");
        _client.subscribe("aura/command/uvc");
        _client.subscribe("aura/command/ionizer");
        _client.subscribe(HA_STATUS_TOPIC);
        if (_diagnostics) {
            _client.publish("aura/diag", _diagnostics, true);
        }
        _publishDiscovery();
    } else {
        Log.info("MQTT connection failed, retrying in %lu s", MQTT_RETRY_INTERVAL_MS / 1000);
    }
}

void MQTTClient::_publishSensor(const char* component, const char* slug, const char* name, const char* config) {
    String id = System.deviceID();
    char topic[128];
    char payload[1024];
    char dev[160];
    snprintf(dev, sizeof(dev),
        "{\"identifiers\":[\"%s\"],\"name\":\"Air Purifier\",\"model\":\"Air\",\"sw_version\":\"1.0\",\"manufacturer\":\"Aura\"}",
        id.c_str());
    snprintf(topic, sizeof(topic), "homeassistant/%s/aura_%s/%s/config", component, id.c_str(), slug);
    int len = snprintf(payload, sizeof(payload),
        "{\"name\":\"%s\",\"state_topic\":\"aura/sensors\",%s,\"availability_topic\":\"%s\",\"unique_id\":\"aura_%s_%s\",\"device\":%s}",
        name, config, AVAILABILITY_TOPIC, slug, id.c_str(), dev);
    if (len < 0 || len >= (int)sizeof(payload)) {
        Log.error("Discovery config for %s too long (%d bytes), skipped", slug, len);
        return;
    }
    _client.publish(topic, payload, true);
}

void MQTTClient::_publishDiscovery() {
    for (auto& s : SENSOR_DISCOVERY) {
        _publishSensor(s.component, s.slug, s.name, s.config);
    }
}

static void (*_fanSpeedHandler)(uint8_t) = nullptr;
static void (*_fanPowerHandler)(bool) = nullptr;
static void (*_presetHandler)(const char*) = nullptr;
static void (*_uvcHandler)(bool) = nullptr;
static void (*_ionizerHandler)(bool) = nullptr;

void MQTTClient::onFanSpeed(void (*cb)(uint8_t)) {
    _fanSpeedHandler = cb;
}

void MQTTClient::onFanPower(void (*cb)(bool)) {
    _fanPowerHandler = cb;
}

void MQTTClient::onPresetCommand(void (*cb)(const char*)) {
    _presetHandler = cb;
}

void MQTTClient::onUvcCommand(void (*cb)(bool)) {
    _uvcHandler = cb;
}

void MQTTClient::onIonizerCommand(void (*cb)(bool)) {
    _ionizerHandler = cb;
}

void _onMessage(char* topic, uint8_t* payload, unsigned int length) {
    if (strcmp(topic, "aura/command/fan_speed") == 0) {
        char msg[length + 1];
        memcpy(msg, payload, length);
        msg[length] = '\0';
        int speed = atoi(msg);
        if (speed >= 0 && speed <= 100 && _fanSpeedHandler) {
            _fanSpeedHandler((uint8_t)speed);
        }
        return;
    }

    if (strcmp(topic, "aura/command/fan_power") == 0) {
        if (_fanPowerHandler) {
            _fanPowerHandler(length == 2 && payload[0] == 'O' && payload[1] == 'N');
        }
        return;
    }

    if (strcmp(topic, "aura/command/preset") == 0) {
        if (_presetHandler && length < 16) {
            char msg[16];
            memcpy(msg, payload, length);
            msg[length] = '\0';
            _presetHandler(msg);
        }
        return;
    }

    if (strcmp(topic, "aura/command/uvc") == 0) {
        if (_uvcHandler) {
            _uvcHandler(length == 2 && payload[0] == 'O' && payload[1] == 'N');
        }
        return;
    }

    if (strcmp(topic, "aura/command/ionizer") == 0) {
        if (_ionizerHandler) {
            _ionizerHandler(length == 2 && payload[0] == 'O' && payload[1] == 'N');
        }
        return;
    }

    // Home Assistant restarted: send discovery again so the entities come back
    if (strcmp(topic, HA_STATUS_TOPIC) == 0) {
        _discoveryRequested = length == 6 && memcmp(payload, "online", 6) == 0;
        return;
    }
}
