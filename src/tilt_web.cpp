#include "tilt_web.h"
#include "tilt_ui.h"
#include "tilt_controller.h"
#include "tilt_imu.h"
#include "tilt_config.h"
#include "tilt_protocol.h"
#include "wifi_manager.h"
#include "ota_updater.h"
#include "config.h"
#include <WiFi.h>

TiltWebServer tiltWeb;

TiltWebServer::TiltWebServer() : server(WEB_SERVER_PORT) {}

void TiltWebServer::sendCorsHeaders() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void TiltWebServer::sendJson(int code, const JsonDocument& doc) {
    String body;
    serializeJson(doc, body);
    sendCorsHeaders();
    server.send(code, "application/json; charset=utf-8", body);
}

void TiltWebServer::sendError(int code, const char* message) {
    JsonDocument doc;
    doc["status"] = "error";
    doc["error"] = message;
    sendJson(code, doc);
}

bool TiltWebServer::readBody(JsonDocument& doc) {
    if (!server.hasArg("plain")) {
        sendError(400, "Відсутнє тіло запиту");
        return false;
    }
    if (deserializeJson(doc, server.arg("plain"))) {
        sendError(400, "Некоректний формат JSON");
        return false;
    }
    return true;
}

void TiltWebServer::route(const char* path, HTTPMethod method,
                          void (TiltWebServer::*handler)()) {
    server.on(path, method, [this, handler]() { (this->*handler)(); });
}

void TiltWebServer::begin() {
    route("/", HTTP_GET, &TiltWebServer::handleRoot);

    struct Item { const char* path; HTTPMethod method; void (TiltWebServer::*handler)(); };
    const Item items[] = {
        {"/api/status", HTTP_GET, &TiltWebServer::handleStatus},
        {"/api/settings", HTTP_GET, &TiltWebServer::handleGetSettings},
        {"/api/settings", HTTP_POST, &TiltWebServer::handleSaveSettings},
        {"/api/cmd", HTTP_POST, &TiltWebServer::handleCommand},
        {"/api/wifi/config", HTTP_GET, &TiltWebServer::handleWiFiConfig},
        {"/api/wifi/scan", HTTP_GET, &TiltWebServer::handleWiFiScan},
        {"/api/wifi/save", HTTP_POST, &TiltWebServer::handleWiFiSave},
        {"/api/wifi/reset", HTTP_POST, &TiltWebServer::handleWiFiReset},
        {"/api/ota/latest", HTTP_GET, &TiltWebServer::handleOtaLatest},
        {"/api/ota/update", HTTP_POST, &TiltWebServer::handleOtaUpdate},
    };
    for (const Item& it : items) {
        route(it.path, it.method, it.handler);
        server.on(it.path, HTTP_OPTIONS, [this]() {
            sendCorsHeaders();
            server.send(204);
        });
    }
    server.onNotFound([this]() { handleNotFound(); });
    server.begin();
    Serial.printf("[Web] HTTP-сервер платформи нахилу запущено на порту %d\n", WEB_SERVER_PORT);
}

void TiltWebServer::handleClient() {
    server.handleClient();
}

void TiltWebServer::handleRoot() {
    sendCorsHeaders();
    server.send_P(200, "text/html; charset=utf-8", PAGE_TILT);
}

void TiltWebServer::handleStatus() {
    const TiltStatus st = tiltCtrl.getStatus();
    const bool staOk = wifiMgr.isConnectedSTA();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["fw"] = TILT_FIRMWARE_VERSION;
    doc["state"] = st.stateStr;
    doc["angle"] = st.gyroAngle;
    doc["motor_angle"] = st.motorAngle;
    doc["target"] = st.targetAngle;
    doc["speed"] = st.currentSpeed;
    doc["homed"] = st.isHomed;
    doc["endstop"] = st.endstopTriggered;
    doc["hold"] = st.holdActive;
    doc["hold_supported"] = TILT_GYRO_LEVELING_ENABLED;
    doc["gyro_ok"] = st.gyroConnected;
    doc["gyro_zero_set"] = st.gyroZeroConfigured;
    doc["pitch"] = st.pitchDeg;
    doc["roll"] = st.rollDeg;
    if (strlen(st.errorMessage) > 0) {
        doc["err"] = st.errorMessage;
    }
    doc["rssi"] = staOk ? WiFi.RSSI() : 0;
    doc["ip"] = wifiMgr.getIPAddress();
    doc["wifi_mode"] = staOk ? "STA" : "AP";
    sendJson(200, doc);
}

void TiltWebServer::handleGetSettings() {
    const TiltHardwareConfig cfg = tiltCtrl.getConfig();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["pin_step"] = cfg.pinStep;
    doc["pin_dir"] = cfg.pinDir;
    doc["pin_enable"] = cfg.pinEnable;
    doc["step_active_low"] = cfg.stepActiveLow;
    doc["dir_positive_high"] = cfg.dirPositiveHigh;
    doc["enable_active_high"] = cfg.enableActiveHigh;

    doc["pin_endstop"] = cfg.pinEndstop;
    doc["endstop_inverted"] = cfg.endstopInverted;
    doc["endstop_debounce_ms"] = cfg.endstopDebounceMs;

    doc["pin_sda"] = cfg.pinSda;
    doc["pin_scl"] = cfg.pinScl;
    doc["mpu_addr"] = cfg.mpuAddress;
    doc["tilt_axis"] = cfg.tiltAxis;

    doc["steps_per_rev"] = cfg.stepsPerRev;
    doc["microsteps"] = cfg.microsteps;
    doc["gear_ratio"] = cfg.gearRatio;

    doc["def_speed"] = cfg.defaultSpeed;
    doc["max_speed"] = cfg.maxSpeed;
    doc["accel"] = cfg.acceleration;
    doc["min_angle"] = cfg.minAngle;
    doc["max_angle"] = cfg.maxAngle;

    doc["homing_dir"] = cfg.homingDirection;
    doc["homing_fast_speed"] = cfg.homingFastSpeed;
    doc["homing_slow_speed"] = cfg.homingSlowSpeed;
    doc["homing_backoff_deg"] = cfg.homingBackoffDeg;
    doc["auto_home"] = cfg.autoHomeOnBoot;
    doc["home_target_angle"] = cfg.homeTargetAngle;
    doc["home_to_target"] = cfg.homeToTarget;

    doc["hold_deadband"] = cfg.holdDeadband;
    doc["hold_kp"] = cfg.holdKp;
    sendJson(200, doc);
}

void TiltWebServer::handleSaveSettings() {
    JsonDocument doc;
    if (!readBody(doc)) return;

    TiltHardwareConfig cfg = tiltCtrl.getConfig();

    if (doc["pin_step"].is<int>()) cfg.pinStep = doc["pin_step"].as<int>();
    if (doc["pin_dir"].is<int>()) cfg.pinDir = doc["pin_dir"].as<int>();
    if (doc["pin_enable"].is<int>()) cfg.pinEnable = doc["pin_enable"].as<int>();
    if (doc["step_active_low"].is<bool>()) cfg.stepActiveLow = doc["step_active_low"].as<bool>();
    if (doc["dir_positive_high"].is<bool>()) cfg.dirPositiveHigh = doc["dir_positive_high"].as<bool>();
    if (doc["enable_active_high"].is<bool>()) cfg.enableActiveHigh = doc["enable_active_high"].as<bool>();

    if (doc["pin_endstop"].is<int>()) cfg.pinEndstop = doc["pin_endstop"].as<int>();
    if (doc["endstop_inverted"].is<bool>()) cfg.endstopInverted = doc["endstop_inverted"].as<bool>();
    if (doc["endstop_debounce_ms"].is<uint32_t>()) cfg.endstopDebounceMs = doc["endstop_debounce_ms"].as<uint32_t>();

    if (doc["pin_sda"].is<int>()) cfg.pinSda = doc["pin_sda"].as<int>();
    if (doc["pin_scl"].is<int>()) cfg.pinScl = doc["pin_scl"].as<int>();
    if (doc["mpu_addr"].is<uint8_t>()) cfg.mpuAddress = doc["mpu_addr"].as<uint8_t>();
    if (doc["tilt_axis"].is<int>()) cfg.tiltAxis = doc["tilt_axis"].as<int>();

    if (doc["steps_per_rev"].is<float>()) cfg.stepsPerRev = doc["steps_per_rev"].as<float>();
    if (doc["microsteps"].is<float>()) cfg.microsteps = doc["microsteps"].as<float>();
    if (doc["gear_ratio"].is<float>()) cfg.gearRatio = doc["gear_ratio"].as<float>();

    if (doc["def_speed"].is<float>()) cfg.defaultSpeed = doc["def_speed"].as<float>();
    if (doc["max_speed"].is<float>()) cfg.maxSpeed = doc["max_speed"].as<float>();
    if (doc["accel"].is<float>()) cfg.acceleration = doc["accel"].as<float>();
    if (doc["min_angle"].is<float>()) cfg.minAngle = doc["min_angle"].as<float>();
    if (doc["max_angle"].is<float>()) cfg.maxAngle = doc["max_angle"].as<float>();

    if (doc["homing_dir"].is<int>()) cfg.homingDirection = doc["homing_dir"].as<int>();
    if (doc["homing_fast_speed"].is<float>()) cfg.homingFastSpeed = doc["homing_fast_speed"].as<float>();
    if (doc["homing_slow_speed"].is<float>()) cfg.homingSlowSpeed = doc["homing_slow_speed"].as<float>();
    if (doc["homing_backoff_deg"].is<float>()) cfg.homingBackoffDeg = doc["homing_backoff_deg"].as<float>();
    if (doc["auto_home"].is<bool>()) cfg.autoHomeOnBoot = doc["auto_home"].as<bool>();
    if (doc["home_target_angle"].is<float>()) cfg.homeTargetAngle = doc["home_target_angle"].as<float>();
    if (doc["home_to_target"].is<bool>()) cfg.homeToTarget = doc["home_to_target"].as<bool>();

    if (doc["hold_deadband"].is<float>()) cfg.holdDeadband = doc["hold_deadband"].as<float>();
    if (doc["hold_kp"].is<float>()) cfg.holdKp = doc["hold_kp"].as<float>();

    bool rebootRequired = false;
    if (!tiltCtrl.applyConfig(cfg, rebootRequired)) {
        sendError(400, "Налаштування відхилено: некоректні значення або зайнятий контролер");
        return;
    }
    Serial.println("[Tilt Web] Нові налаштування прийнято та збережено в NVS.");

    JsonDocument resp;
    resp["status"] = "ok";
    if (rebootRequired) {
        resp["reboot"] = true;
        resp["message"] = "Зміна критичних пінів: контролер перезавантажується...";
    }
    sendJson(200, resp);

    if (rebootRequired) {
        Serial.println("[Tilt Web] Зміна критичних пінів: перезавантаження через 1 секунду...");
        wifiMgr.scheduleRestart(1000);
    }
}

void TiltWebServer::handleCommand() {
    JsonDocument req;
    if (!readBody(req)) return;
    const char* cmd = req["cmd"] | "";

    if (strcmp(cmd, "move") == 0) {
        const float angle = req["angle"] | 0.0f;
        const float speed = req["speed"] | 0.0f;
        const bool relative = req["relative"] | false;
        if (!tiltCtrl.moveTo(angle, speed, relative)) {
            sendError(409, "Рух не виконано: триває пошук крайньої точки або контролер зайнятий");
            return;
        }
    } else if (strcmp(cmd, "home") == 0) {
        if (!tiltCtrl.startHoming(true)) {
            sendError(409, "Пошук крайньої точки вже виконується або контролер зайнятий");
            return;
        }
    } else if (strcmp(cmd, "stop") == 0) {
        tiltCtrl.emergencyStop();
    } else if (strcmp(cmd, "zero") == 0) {
        tiltCtrl.setZero();
    } else if (strcmp(cmd, "home_here") == 0) {
        if (!tiltCtrl.setHomeTargetHere()) {
            server.send(409, "application/json", "{\"status\":\"error\",\"error\":\"Позиція зайнята, повторіть пізніше\"}");
            return;
        }
    } else if (strcmp(cmd, "gyro_zero") == 0 || strcmp(cmd, "gyro_cal") == 0) {
        if (!tiltImu.isConnected()) {
            sendError(409, "Гіроскоп MPU-6050 не підключено");
            return;
        }
        // Лише постановка в чергу: виконає задача керування
        if (strcmp(cmd, "gyro_zero") == 0) {
            tiltCtrl.requestGyroZero();
        } else {
            tiltCtrl.requestGyroCal();
        }
    } else if (strcmp(cmd, "hold") == 0) {
        const bool enabled = req["enabled"] | false;
        const float target = req["target"] | 0.0f;
        tiltCtrl.setHoldActive(enabled, target);
    } else {
        sendError(400, "Невідома команда");
        return;
    }

    JsonDocument doc;
    doc["status"] = "ok";
    doc["cmd"] = cmd;
    sendJson(200, doc);
}

void TiltWebServer::handleWiFiConfig() {
    const WiFiSettings cfg = wifiMgr.getSettings();
    JsonDocument doc;
    doc["status"] = "ok";
    doc["mode"] = wifiMgr.getModeStr();
    doc["ip"] = wifiMgr.getIPAddress();
    doc["connected"] = wifiMgr.isConnectedSTA();
    doc["current_ssid"] = wifiMgr.getCurrentSSID();
    doc["sta_ssid"] = cfg.staSSID;
    doc["ap_ssid"] = cfg.apSSID;
    sendJson(200, doc);
}

void TiltWebServer::handleWiFiScan() {
    JsonDocument doc;
    doc["status"] = "ok";
    JsonArray networks = doc["networks"].to<JsonArray>();
    wifiMgr.scanNetworks(networks);
    sendJson(200, doc);
}

void TiltWebServer::handleWiFiSave() {
    JsonDocument req;
    if (!readBody(req)) return;
    const String apPass = req["ap_pass"] | "";
    if (apPass.length() > 0 && apPass.length() < 8) {
        sendError(400, "Пароль точки доступу має містити щонайменше 8 символів або бути порожнім");
        return;
    }
    if (!wifiMgr.saveSettings(req["sta_ssid"] | "", req["sta_pass"] | "",
                              req["ap_ssid"] | "", apPass)) {
        sendError(500, "Не вдалося зберегти налаштування у пам'ять NVS");
        return;
    }
    wifiMgr.scheduleRestart(1500);
    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Налаштування Wi-Fi збережено. Контролер перезавантажується...";
    sendJson(200, doc);
}

void TiltWebServer::handleWiFiReset() {
    if (!wifiMgr.resetSettings()) {
        sendError(500, "Не вдалося скинути налаштування");
        return;
    }
    wifiMgr.scheduleRestart(1500);
    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Налаштування мережі скинуто до вихідних. Перезавантаження...";
    sendJson(200, doc);
}

void TiltWebServer::handleOtaLatest() {
    const OtaReleaseInfo info = otaUpdater.getLatestRelease("tilt_platform.bin");
    JsonDocument doc;
    doc["status"] = info.available ? "ok" : "error";
    doc["current_version"] = TILT_FIRMWARE_VERSION;
    if (info.available) {
        doc["tag"] = info.tagName;
        doc["asset"] = info.assetName;
        doc["size"] = info.assetSize;
    } else {
        doc["error"] = info.error;
    }
    sendJson(info.available ? 200 : 502, doc);
}

void TiltWebServer::handleOtaUpdate() {
    if (!wifiMgr.isConnectedSTA()) {
        sendError(503, "OTA доступне лише при підключенні до роутера з Інтернетом; точка доступу не має виходу в Інтернет");
        return;
    }
    // Під час запису прошивки платформа не повинна рухатися
    tiltCtrl.emergencyStop();
    String error;
    if (!otaUpdater.installLatestRelease(error, "tilt_platform.bin")) {
        sendError(502, error.c_str());
        return;
    }
    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Оновлення записано. Контролер перезавантажується...";
    sendJson(200, doc);
    wifiMgr.scheduleRestart(1500);
}

void TiltWebServer::handleNotFound() {
    sendError(404, "Ендпоінт не знайдено");
}
