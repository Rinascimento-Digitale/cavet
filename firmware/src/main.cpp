#include <Arduino.h>
#include <ArduinoJson.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WebSocketsClient.h>
#include <WiFi.h>
#include <Wire.h>

#include "alarm_controller.h"

namespace {

constexpr uint8_t kPinTamperN = 2;
constexpr uint8_t kPinPcfIntN = 3;
constexpr uint8_t kPinOut1Siren = 4;
constexpr uint8_t kPinOut2Aux = 5;
constexpr uint8_t kPinI2cSda = 6;
constexpr uint8_t kPinI2cScl = 7;
constexpr uint8_t kPinStatusLed = 8;
constexpr uint8_t kPcf8574Addr = 0x20;

Preferences prefs;
WebServer server(80);
WebSocketsClient wsClient;
cavet::AlarmController controller;

String deviceId;
String apiToken;
String wifiSsid;
String wifiPass;
String cloudHost;
uint16_t cloudPort = 443;
bool cloudEnabled = false;
uint32_t lastPushMs = 0;

uint8_t readPcf8574Mask() {
    if (Wire.requestFrom(kPcf8574Addr, static_cast<uint8_t>(1)) == 1) {
        return Wire.read();
    }
    // Fail-safe default: all bits high (open loop) if expander does not respond.
    return 0xFF;
}

bool isAuthorized() {
    if (apiToken.length() == 0) {
        return false;
    }
    String auth = server.header("Authorization");
    return auth == ("Bearer " + apiToken);
}

String buildStateJson() {
    const auto& st = controller.state();
    JsonDocument doc;
    doc["device_id"] = deviceId;
    doc["status"] = cavet::status_to_string(st.status);
    doc["siren_active"] = st.siren_active;
    doc["aux_active"] = st.aux_active;
    doc["tamper"] = st.tamper;
    doc["exit_delay_s"] = st.exit_delay_s;
    doc["entry_delay_s"] = st.entry_delay_s;
    doc["max_siren_s"] = st.max_siren_s;
    doc["uptime_s"] = millis() / 1000U;

    JsonArray zones = doc["zones"].to<JsonArray>();
    for (size_t i = 0; i < cavet::kNumZones; ++i) {
        const auto& z = st.zones[i];
        JsonObject zo = zones.add<JsonObject>();
        zo["id"] = z.id;
        zo["name"] = z.name;
        zo["nc"] = z.nc;
        zo["debounce_ms"] = z.debounce_ms;
        zo["bypassed"] = z.bypassed;
        zo["perimeter"] = z.perimeter;
        zo["triggered"] = z.triggered;
        zo["trip_count"] = z.trip_count;
    }

    String out;
    serializeJson(doc, out);
    return out;
}

void applyCommandJson(const String& body) {
    JsonDocument doc;
    if (deserializeJson(doc, body) != DeserializationError::Ok) {
        return;
    }
    const uint32_t now = millis();

    if (doc["exit_delay_s"].is<uint32_t>() || doc["entry_delay_s"].is<uint32_t>() || doc["max_siren_s"].is<uint32_t>()) {
        const auto& st = controller.state();
        uint32_t exitS = doc["exit_delay_s"] | st.exit_delay_s;
        uint32_t entryS = doc["entry_delay_s"] | st.entry_delay_s;
        uint32_t maxSirenS = doc["max_siren_s"] | st.max_siren_s;
        controller.set_delays(exitS, entryS, maxSirenS);
        prefs.putUInt("exit_delay_s", exitS);
        prefs.putUInt("entry_delay_s", entryS);
        prefs.putUInt("max_siren_s", maxSirenS);
    }

    if (doc["zone_id"].is<uint8_t>()) {
        uint8_t zid = doc["zone_id"].as<uint8_t>();
        if (doc["bypassed"].is<bool>()) {
            controller.set_zone_bypass(zid, doc["bypassed"].as<bool>());
        }
        if (doc["nc"].is<bool>()) {
            controller.set_zone_polarity(zid, doc["nc"].as<bool>());
        }
        if (doc["debounce_ms"].is<uint32_t>()) {
            controller.set_zone_debounce(zid, doc["debounce_ms"].as<uint32_t>());
        }
    }

    if (doc["siren"].is<bool>()) {
        controller.set_siren(doc["siren"].as<bool>(), now);
    }
    if (doc["aux"].is<bool>()) {
        controller.set_aux(doc["aux"].as<bool>());
    }

    if (doc["action"].is<const char*>()) {
        String act = doc["action"].as<String>();
        if (act == "disarm") {
            controller.command_disarm(now);
        } else if (act == "arm_home") {
            controller.command_arm_home(now);
        } else if (act == "arm_away") {
            controller.command_arm_away(now);
        } else if (act == "trigger") {
            controller.command_trigger(now);
        }
    }
}

void pushCloudState() {
    if (!cloudEnabled || !wsClient.isConnected()) {
        return;
    }
    String payload = "{\"type\":\"state\",\"data\":" + buildStateJson() + "}";
    wsClient.sendTXT(payload);
}

void setupHttpApi() {
    const char* headerKeys[] = {"Authorization"};
    server.collectHeaders(headerKeys, 1);

    server.on("/api/v1/state", HTTP_GET, []() {
        if (!isAuthorized()) {
            server.send(401, "application/json", "{\"error\":\"unauthorized\"}");
            return;
        }
        server.send(200, "application/json", buildStateJson());
    });
    server.on("/api/v1/command", HTTP_POST, []() {
        if (!isAuthorized()) {
            server.send(401, "application/json", "{\"error\":\"unauthorized\"}");
            return;
        }
        applyCommandJson(server.arg("plain"));
        pushCloudState();
        server.send(200, "application/json", buildStateJson());
    });
    server.on("/", HTTP_GET, []() {
        String html = "<!doctype html><meta charset=utf-8><title>Cavet</title>"
                      "<h1>Limen Cavet (" + deviceId + ")</h1>"
                      "<p>Authenticated local wired alarm API active.</p>";
        server.send(200, "text/html", html);
    });
    server.begin();
}

void onWsEvent(WStype_t type, uint8_t* payload, size_t length) {
    if (type == WStype_CONNECTED) {
        pushCloudState();
    } else if (type == WStype_TEXT) {
        String msg(reinterpret_cast<const char*>(payload), length);
        applyCommandJson(msg);
        pushCloudState();
    }
}

}  // namespace

void setup() {
    Serial.begin(115200);
    // Wi-Fi only (no BLE): explicitly disable Bluetooth
    btStop();

    pinMode(kPinTamperN, INPUT_PULLUP);
    pinMode(kPinPcfIntN, INPUT_PULLUP);
    pinMode(kPinOut1Siren, OUTPUT);
    pinMode(kPinOut2Aux, OUTPUT);
    pinMode(kPinStatusLed, OUTPUT);
    digitalWrite(kPinOut1Siren, LOW);
    digitalWrite(kPinOut2Aux, LOW);

    Wire.begin(kPinI2cSda, kPinI2cScl);
    // Write 0xFF to PCF8574 so all 8 quasi-bidirectional pins act as inputs.
    Wire.beginTransmission(kPcf8574Addr);
    Wire.write(0xFF);
    Wire.endTransmission();

    prefs.begin("cavet", false);
    uint64_t mac = ESP.getEfuseMac();
    char idBuf[24];
    snprintf(idBuf, sizeof(idBuf), "cavet-%04x", static_cast<uint16_t>(mac & 0xFFFF));
    deviceId = prefs.getString("device_id", idBuf);
    apiToken = prefs.getString("api_token", "change-me-on-provisioning");

    controller.set_delays(
        prefs.getUInt("exit_delay_s", 30),
        prefs.getUInt("entry_delay_s", 20),
        prefs.getUInt("max_siren_s", 180));

    wifiSsid = prefs.getString("wifi_ssid", "");
    wifiPass = prefs.getString("wifi_pass", "");
    cloudHost = prefs.getString("cloud_host", "");
    cloudPort = prefs.getUShort("cloud_port", 443);

    if (wifiSsid.length() > 0) {
        WiFi.mode(WIFI_STA);
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
        uint32_t start = millis();
        while (WiFi.status() != WL_CONNECTED && millis() - start < 15000) {
            delay(100);
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        if (MDNS.begin(deviceId.c_str())) {
            MDNS.addService("cavet", "tcp", 80);
            MDNS.addServiceTxt("cavet", "tcp", "id", deviceId);
        }
        if (cloudHost.length() > 0) {
            cloudEnabled = true;
            String path = "/ws/device?id=" + deviceId + "&token=" + apiToken;
            wsClient.beginSSL(cloudHost.c_str(), cloudPort, path.c_str());
            wsClient.onEvent(onWsEvent);
            wsClient.setReconnectInterval(5000);
        }
    } else {
        WiFi.mode(WIFI_AP);
        String apPass = prefs.getString("ap_pass", "cavet-setup-2026");
        WiFi.softAP(deviceId.c_str(), apPass.c_str());
    }

    setupHttpApi();
}

void loop() {
    const uint32_t now = millis();
    const uint8_t pcfMask = readPcf8574Mask();

    cavet::SensorInput in;
    for (size_t i = 0; i < cavet::kNumZones; ++i) {
        // Optocoupler conducts (pin LOW) when the external 12V loop is closed.
        in.loop_closed[i] = ((pcfMask & (1U << i)) == 0);
    }
    in.tamper = (digitalRead(kPinTamperN) == HIGH);

    controller.tick(now, in);

    const auto& st = controller.state();
    digitalWrite(kPinOut1Siren, st.siren_active ? HIGH : LOW);
    digitalWrite(kPinOut2Aux, st.aux_active ? HIGH : LOW);
    digitalWrite(kPinStatusLed, (st.status == cavet::AlarmStatus::Triggered || st.tamper) ? HIGH : LOW);

    server.handleClient();
    if (cloudEnabled) {
        wsClient.loop();
        if (now - lastPushMs >= 15000U) {
            pushCloudState();
            lastPushMs = now;
        }
    }
    delay(5);
}
