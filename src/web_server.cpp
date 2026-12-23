#include "web_server.h"
#include "web_ui.h"
#include "motion_controller.h"
#include "wifi_manager.h"
#include "config.h"
#include "imu_sensor.h"
#include "ota_updater.h"
#include "platform_link.h"
#include <ArduinoJson.h>

TableWebServer webServer;

TableWebServer::TableWebServer() : server(WEB_SERVER_PORT) {}

void TableWebServer::begin() {
    setupRoutes();
    server.begin();
    Serial.printf("[Web] HTTP-сервер запущено на порту %d\n", WEB_SERVER_PORT);
}

void TableWebServer::handleClient() {
    server.handleClient();
}

void TableWebServer::sendCorsHeaders() {
    server.sendHeader("Access-Control-Allow-Origin", "*");
    server.sendHeader("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
    server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void TableWebServer::handleOptions() {
    sendCorsHeaders();
    server.send(204); // Немає вмісту
}

void TableWebServer::setupRoutes() {
    // Головна веб-сторінка
    server.on("/", HTTP_GET, [this]() { handleRoot(); });

    // CORS preflight запити
    server.on("/api/status", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/home", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/move", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/stop", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/zero", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/settings", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/imu/scan", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/imu/calibrate", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/imu/zero", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/automatic/start", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/automatic/stop", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/ota/latest", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/ota/update", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/wifi/config", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/wifi/scan", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/wifi/save", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/wifi/reset", HTTP_OPTIONS, [this]() { handleOptions(); });

    // CORS preflight запити для платформи нахилу
    server.on("/api/tilt/status", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/move", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/home", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/stop", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/zero", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/gyro/zero", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/gyro/calibrate", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/hold", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/settings", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/config", HTTP_OPTIONS, [this]() { handleOptions(); });
    server.on("/api/tilt/cmd", HTTP_OPTIONS, [this]() { handleOptions(); });

    // REST API ендпоінти столу
    server.on("/api/status", HTTP_GET, [this]() { handleStatus(); });
    server.on("/api/home", HTTP_POST, [this]() { handleHome(); });
    server.on("/api/move", HTTP_POST, [this]() { handleMove(); });
    server.on("/api/stop", HTTP_POST, [this]() { handleStop(); });
    server.on("/api/zero", HTTP_POST, [this]() { handleZero(); });

    // Налаштування кінцевика столу
    server.on("/api/settings", HTTP_GET, [this]() { handleGetSettings(); });
    server.on("/api/settings", HTTP_POST, [this]() { handleSaveSettings(); });
    server.on("/api/imu/scan", HTTP_GET, [this]() { handleImuScan(); });
    server.on("/api/imu/calibrate", HTTP_POST, [this]() { handleImuCalibrate(); });
    server.on("/api/imu/zero", HTTP_POST, [this]() { handleImuZero(); });
    server.on("/api/automatic/start", HTTP_POST, [this]() { handleAutomaticStart(); });
    server.on("/api/automatic/stop", HTTP_POST, [this]() { handleAutomaticStop(); });
    server.on("/api/ota/latest", HTTP_GET, [this]() { handleOtaLatest(); });
    server.on("/api/ota/update", HTTP_POST, [this]() { handleOtaUpdate(); });

    // Налаштування Wi-Fi
    server.on("/api/wifi/config", HTTP_GET, [this]() { handleWiFiConfig(); });
    server.on("/api/wifi/scan", HTTP_GET, [this]() { handleWiFiScan(); });
    server.on("/api/wifi/save", HTTP_POST, [this]() { handleWiFiSave(); });
    server.on("/api/wifi/reset", HTTP_POST, [this]() { handleWiFiReset(); });

    // REST API платформи нахилу (проксі до плати по Wi-Fi)
    server.on("/api/tilt/status", HTTP_GET, [this]() { handleTiltStatus(); });
    server.on("/api/tilt/config", HTTP_GET, [this]() { handleTiltGetConfig(); });
    server.on("/api/tilt/config", HTTP_POST, [this]() { handleTiltSaveConfig(); });
    server.on("/api/tilt/discover", HTTP_POST, [this]() { handleTiltDiscover(); });
    server.on("/api/tilt/cmd", HTTP_POST, [this]() { handleTiltCmd(); });
    server.on("/api/tilt/move", HTTP_POST, [this]() { handleTiltMove(); });
    server.on("/api/tilt/home", HTTP_POST, [this]() { handleTiltHome(); });
    server.on("/api/tilt/stop", HTTP_POST, [this]() { handleTiltStop(); });
    server.on("/api/tilt/zero", HTTP_POST, [this]() { handleTiltZero(); });
    server.on("/api/tilt/gyro/zero", HTTP_POST, [this]() { handleTiltGyroZero(); });
    server.on("/api/tilt/gyro/calibrate", HTTP_POST, [this]() { handleTiltGyroCalibrate(); });
    server.on("/api/tilt/hold", HTTP_POST, [this]() { handleTiltHold(); });
    server.on("/api/tilt/settings", HTTP_GET, [this]() { handleTiltGetSettings(); });
    server.on("/api/tilt/settings", HTTP_POST, [this]() { handleTiltSaveSettings(); });

    // 404 Сторінку не знайдено
    server.onNotFound([this]() { handleNotFound(); });
}

void TableWebServer::handleRoot() {
    sendCorsHeaders();
    server.send_P(200, "text/html", PAGE_INDEX);
}

void TableWebServer::handleStatus() {
    sendCorsHeaders();
    MotionStatus st = motionCtrl.getStatus();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["firmware_version"] = FIRMWARE_VERSION;
    doc["state"] = st.stateStr;
    doc["current_angle"] = st.currentAngle;
    doc["current_position_steps"] = st.currentPositionSteps;
    doc["position_updated_ms"] = st.positionUpdatedMs;
    doc["target_angle"] = st.targetAngle;
    doc["speed"] = st.currentSpeed;
    doc["is_homed"] = st.isHomed;
    doc["endstop_triggered"] = st.endstopTriggered;
    doc["automatic_enabled"] = st.automaticEnabled;
    doc["automatic_angle"] = st.automaticAngle;
    doc["automatic_speed"] = st.automaticSpeed;
    doc["automatic_interval_ms"] = st.automaticIntervalMs;
    ImuStatus imu = imuSensor.getStatus();
    doc["imu_initialized"] = imu.initialized;
    doc["imu_mpu6050_connected"] = imu.mpu6050Connected;
    doc["imu_barometer_connected"] = imu.barometerConnected;
    doc["imu_pitch_deg"] = imu.pitchDeg;
    doc["imu_roll_deg"] = imu.rollDeg;
    doc["imu_gyro_x_dps"] = imu.gyroXDegS;
    doc["imu_gyro_y_dps"] = imu.gyroYDegS;
    doc["imu_gyro_z_dps"] = imu.gyroZDegS;
    doc["imu_updated_ms"] = imu.updatedAtMs;
    if (strlen(imu.errorMessage) > 0) {
        doc["imu_error"] = imu.errorMessage;
    }
    if (strlen(st.errorMessage) > 0) {
        doc["error"] = st.errorMessage;
    }

    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
}

void TableWebServer::handleImuScan() {
    sendCorsHeaders();
    ImuScanResult scan = imuSensor.scanBus();
    JsonDocument doc;
    doc["status"] = "ok";
    JsonArray addresses = doc["addresses"].to<JsonArray>();
    for (uint8_t i = 0; i < scan.count; ++i) {
        addresses.add(scan.addresses[i]);
    }
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
}

void TableWebServer::handleImuCalibrate() {
    sendCorsHeaders();
    JsonDocument doc;
    doc["status"] = imuSensor.calibrateGyro() ? "ok" : "error";
    if (doc["status"] == "error") {
        doc["error"] = "Не вдалося відкалібрувати гіроскоп. Перевірте підключення та нерухомість датчика.";
    }
    String response;
    serializeJson(doc, response);
    server.send(doc["status"] == "ok" ? 200 : 500, "application/json", response);
}

void TableWebServer::handleImuZero() {
    sendCorsHeaders();
    JsonDocument doc;
    doc["status"] = imuSensor.zeroOrientation() ? "ok" : "error";
    if (doc["status"] == "error") {
        doc["error"] = "IMU не ініціалізовано";
    }
    String response;
    serializeJson(doc, response);
    server.send(doc["status"] == "ok" ? 200 : 500, "application/json", response);
}

void TableWebServer::handleAutomaticStart() {
    sendCorsHeaders();
    JsonDocument doc;
    if (!server.hasArg("plain") ||
        deserializeJson(doc, server.arg("plain"))) {
        doc["status"] = "error";
        doc["error"] = "Некоректне тіло запиту";
        String response;
        serializeJson(doc, response);
        server.send(400, "application/json", response);
        return;
    }

    const float angle = doc["angle"] | 0.0f;
    const float speed = doc["speed"] | 0.0f;
    const uint32_t intervalMs = doc["interval_ms"] | 0UL;
    JsonDocument responseDoc;
    if (!motionCtrl.startAutomatic(angle, speed, intervalMs)) {
        responseDoc["status"] = "error";
        responseDoc["error"] = "Перевірте кут, швидкість та інтервал (мінімум 100 мс)";
        String response;
        serializeJson(responseDoc, response);
        server.send(400, "application/json", response);
        return;
    }
    responseDoc["status"] = "ok";
    responseDoc["message"] = "Автоматичний режим запущено";
    String response;
    serializeJson(responseDoc, response);
    server.send(200, "application/json", response);
}

void TableWebServer::handleAutomaticStop() {
    sendCorsHeaders();
    motionCtrl.stopAutomatic();
    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Автоматичний режим зупинено";
    String response;
    serializeJson(doc, response);
    server.send(200, "application/json", response);
}

void TableWebServer::handleOtaLatest() {
    sendCorsHeaders();
    OtaReleaseInfo info = otaUpdater.getLatestRelease();
    JsonDocument doc;
    doc["status"] = info.available ? "ok" : "error";
    doc["current_version"] = FIRMWARE_VERSION;
    if (info.available) {
        doc["tag"] = info.tagName;
        doc["asset"] = info.assetName;
        doc["size"] = info.assetSize;
    } else {
        doc["error"] = info.error;
    }
    String response;
    serializeJson(doc, response);
    server.send(info.available ? 200 : 502, "application/json", response);
}

void TableWebServer::handleOtaUpdate() {
    sendCorsHeaders();
    if (!wifiMgr.isConnectedSTA()) {
        JsonDocument doc;
        doc["status"] = "error";
        doc["message"] = "OTA доступне лише при підключенні до роутера з Інтернетом; SoftAP не має виходу в Інтернет";
        String response;
        serializeJson(doc, response);
        server.send(503, "application/json", response);
        return;
    }
    String error;
    const bool success = otaUpdater.installLatestRelease(error);
    JsonDocument doc;
    doc["status"] = success ? "ok" : "error";
    doc["message"] = success ? "Оновлення записано. Контролер перезавантажується..."
                             : error;
    String response;
    serializeJson(doc, response);
    server.send(success ? 200 : 502, "application/json", response);
    if (success) {
        wifiMgr.scheduleRestart(1500);
    }
}

void TableWebServer::handleHome() {
    sendCorsHeaders();

    if (motionCtrl.startHoming()) {
        JsonDocument doc;
        doc["status"] = "ok";
        doc["message"] = "Калібрування запущено";
        String res;
        serializeJson(doc, res);
        server.send(200, "application/json", res);
    } else {
        JsonDocument doc;
        doc["status"] = "error";
        doc["error"] = "Неможливо запустити калібрування (контролер зайнятий)";
        String res;
        serializeJson(doc, res);
        server.send(409, "application/json", res);
    }
}

void TableWebServer::handleMove() {
    sendCorsHeaders();

    if (!server.hasArg("plain")) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Відсутнє тіло запиту";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    JsonDocument reqDoc;
    DeserializationError err = deserializeJson(reqDoc, server.arg("plain"));
    if (err) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Некоректний формат JSON";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    if (!reqDoc["angle"].is<float>()) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Поле 'angle' (float) є обов'язковим";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    float angle = reqDoc["angle"].as<float>();
    float speed = reqDoc["speed"] | DEFAULT_SPEED_DEG_S;
    bool relative = reqDoc["relative"] | false;

    if (motionCtrl.moveTo(angle, speed, relative)) {
        JsonDocument respDoc;
        respDoc["status"] = "ok";
        respDoc["message"] = "Команду повороту прийнято";
        respDoc["target_angle"] = angle;
        respDoc["speed"] = speed;
        respDoc["relative"] = relative;
        String res;
        serializeJson(respDoc, res);
        server.send(200, "application/json", res);
    } else {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Неможливо виконати поворот (триває калібрування або контролер зайнятий)";
        String res;
        serializeJson(errDoc, res);
        server.send(409, "application/json", res);
    }
}

void TableWebServer::handleStop() {
    sendCorsHeaders();
    motionCtrl.stopAutomatic();
    motionCtrl.emergencyStop();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Двигун зупинено";
    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleZero() {
    sendCorsHeaders();
    motionCtrl.setZero();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["message"] = "Поточну позицію встановлено як 0.0 градусів";
    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleGetSettings() {
    sendCorsHeaders();
    HardwareConfig cfg = motionCtrl.getConfig();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["pin_step"] = cfg.pinStep;
    doc["pin_dir"] = cfg.pinDir;
    doc["pin_enable"] = cfg.pinEnable;
    doc["pin_endstop"] = cfg.pinEndstop;
    doc["pin_button_left"] = cfg.pinButtonLeft;
    doc["pin_button_right"] = cfg.pinButtonRight;
    doc["pin_button_stop"] = cfg.pinButtonStop;

    doc["invert_dir"] = !cfg.dirPositiveHigh;
    doc["dir_positive_high"] = cfg.dirPositiveHigh;
    doc["step_active_low"] = cfg.stepActiveLow;
    doc["enable_active_high"] = cfg.enableActiveHigh;
    doc["endstop_inverted"] = cfg.endstopInverted;
    doc["endstop_debounce_ms"] = cfg.endstopDebounceMs;
    doc["button_left_inverted"] = cfg.buttonLeftInverted;
    doc["button_right_inverted"] = cfg.buttonRightInverted;
    doc["button_stop_inverted"] = cfg.buttonStopInverted;

    doc["motor_teeth"] = cfg.motorTeeth;
    doc["table_teeth"] = cfg.tableTeeth;
    doc["gear_ratio"] = cfg.getGearRatio();
    doc["steps_per_rev"] = cfg.stepsPerRev;
    doc["microsteps"] = cfg.microsteps;
    doc["steps_per_degree"] = cfg.getStepsPerDegree();

    doc["default_speed"] = cfg.defaultSpeed;
    doc["max_speed"] = cfg.maxSpeed;
    doc["acceleration"] = cfg.acceleration;
    doc["stop_deceleration"] = cfg.stopDeceleration;
    doc["button_move_speed"] = cfg.buttonMoveSpeed;
    doc["button_move_angle"] = cfg.buttonMoveAngle;

    doc["homing_direction"] = cfg.homingDirection;
    doc["homing_fast_speed"] = cfg.homingFastSpeed;
    doc["homing_backoff_speed"] = cfg.homingBackoffSpeed;
    doc["homing_slow_speed"] = cfg.homingSlowSpeed;
    doc["auto_home_on_boot"] = cfg.autoHomeOnBoot;
    doc["rotation_limit_deg"] = cfg.rotationLimitDeg;
    ImuConfig imuCfg = imuSensor.getConfig();
    doc["i2c_sda_pin"] = imuCfg.sdaPin;
    doc["i2c_scl_pin"] = imuCfg.sclPin;
    doc["mpu6050_address"] = imuCfg.mpu6050Address;
    doc["barometer_address"] = imuCfg.barometerAddress;

    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleSaveSettings() {
    sendCorsHeaders();

    if (!server.hasArg("plain")) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Відсутнє тіло запиту";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    JsonDocument reqDoc;
    DeserializationError err = deserializeJson(reqDoc, server.arg("plain"));
    if (err) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Некоректний формат JSON";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    HardwareConfig cfg = motionCtrl.getConfig();

    if (reqDoc["pin_step"].is<int>()) cfg.pinStep = reqDoc["pin_step"].as<int>();
    if (reqDoc["pin_dir"].is<int>()) cfg.pinDir = reqDoc["pin_dir"].as<int>();
    if (reqDoc["pin_enable"].is<int>()) cfg.pinEnable = reqDoc["pin_enable"].as<int>();
    if (reqDoc["pin_endstop"].is<int>()) cfg.pinEndstop = reqDoc["pin_endstop"].as<int>();
    if (reqDoc["pin_button_left"].is<int>()) cfg.pinButtonLeft = reqDoc["pin_button_left"].as<int>();
    if (reqDoc["pin_button_right"].is<int>()) cfg.pinButtonRight = reqDoc["pin_button_right"].as<int>();
    if (reqDoc["pin_button_stop"].is<int>()) cfg.pinButtonStop = reqDoc["pin_button_stop"].as<int>();

    if (reqDoc["invert_dir"].is<bool>()) cfg.dirPositiveHigh = !reqDoc["invert_dir"].as<bool>();
    if (reqDoc["dir_positive_high"].is<bool>()) cfg.dirPositiveHigh = reqDoc["dir_positive_high"].as<bool>();
    if (reqDoc["step_active_low"].is<bool>()) cfg.stepActiveLow = reqDoc["step_active_low"].as<bool>();
    if (reqDoc["enable_active_high"].is<bool>()) cfg.enableActiveHigh = reqDoc["enable_active_high"].as<bool>();
    if (reqDoc["endstop_inverted"].is<bool>()) cfg.endstopInverted = reqDoc["endstop_inverted"].as<bool>();
    if (reqDoc["endstop_debounce_ms"].is<uint32_t>()) cfg.endstopDebounceMs = reqDoc["endstop_debounce_ms"].as<uint32_t>();
    if (reqDoc["button_left_inverted"].is<bool>()) cfg.buttonLeftInverted = reqDoc["button_left_inverted"].as<bool>();
    if (reqDoc["button_right_inverted"].is<bool>()) cfg.buttonRightInverted = reqDoc["button_right_inverted"].as<bool>();
    if (reqDoc["button_stop_inverted"].is<bool>()) cfg.buttonStopInverted = reqDoc["button_stop_inverted"].as<bool>();

    if (reqDoc["motor_teeth"].is<float>()) cfg.motorTeeth = reqDoc["motor_teeth"].as<float>();
    if (reqDoc["table_teeth"].is<float>()) cfg.tableTeeth = reqDoc["table_teeth"].as<float>();
    if (reqDoc["steps_per_rev"].is<float>()) cfg.stepsPerRev = reqDoc["steps_per_rev"].as<float>();
    if (reqDoc["microsteps"].is<float>()) cfg.microsteps = reqDoc["microsteps"].as<float>();

    if (reqDoc["default_speed"].is<float>()) cfg.defaultSpeed = reqDoc["default_speed"].as<float>();
    if (reqDoc["max_speed"].is<float>()) cfg.maxSpeed = reqDoc["max_speed"].as<float>();
    if (reqDoc["acceleration"].is<float>()) cfg.acceleration = reqDoc["acceleration"].as<float>();
    if (reqDoc["stop_deceleration"].is<float>()) cfg.stopDeceleration = reqDoc["stop_deceleration"].as<float>();
    if (reqDoc["button_move_speed"].is<float>()) cfg.buttonMoveSpeed = reqDoc["button_move_speed"].as<float>();
    if (reqDoc["button_move_angle"].is<float>()) cfg.buttonMoveAngle = reqDoc["button_move_angle"].as<float>();

    if (cfg.buttonMoveSpeed <= 0.0f || cfg.buttonMoveAngle <= 0.0f ||
        cfg.stopDeceleration <= 0.0f ||
        cfg.homingFastSpeed <= 0.0f || cfg.homingBackoffSpeed <= 0.0f ||
        cfg.homingSlowSpeed <= 0.0f || cfg.homingFastSpeed > cfg.maxSpeed ||
        cfg.homingBackoffSpeed > cfg.maxSpeed ||
        cfg.homingSlowSpeed > cfg.maxSpeed) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Швидкості повинні бути більшими за 0 і не перевищувати максимальну швидкість";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    if (reqDoc["homing_direction"].is<int>()) cfg.homingDirection = reqDoc["homing_direction"].as<int>();
    if (reqDoc["homing_fast_speed"].is<float>()) cfg.homingFastSpeed = reqDoc["homing_fast_speed"].as<float>();
    if (reqDoc["homing_backoff_speed"].is<float>()) cfg.homingBackoffSpeed = reqDoc["homing_backoff_speed"].as<float>();
    if (reqDoc["homing_slow_speed"].is<float>()) cfg.homingSlowSpeed = reqDoc["homing_slow_speed"].as<float>();
    if (reqDoc["auto_home_on_boot"].is<bool>()) cfg.autoHomeOnBoot = reqDoc["auto_home_on_boot"].as<bool>();
    if (reqDoc["rotation_limit_deg"].is<float>()) cfg.rotationLimitDeg = reqDoc["rotation_limit_deg"].as<float>();

    if (cfg.rotationLimitDeg < 1.0f ||
        cfg.rotationLimitDeg > MAX_ROTATION_LIMIT_DEG) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Межа повороту має бути від 1 до 1080 градусів";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    ImuConfig imuCfg = imuSensor.getConfig();
    if (reqDoc["i2c_sda_pin"].is<int>()) imuCfg.sdaPin = reqDoc["i2c_sda_pin"].as<int>();
    if (reqDoc["i2c_scl_pin"].is<int>()) imuCfg.sclPin = reqDoc["i2c_scl_pin"].as<int>();
    if (reqDoc["mpu6050_address"].is<int>()) imuCfg.mpu6050Address = reqDoc["mpu6050_address"].as<int>();
    if (reqDoc["barometer_address"].is<int>()) imuCfg.barometerAddress = reqDoc["barometer_address"].as<int>();

    if (imuCfg.sdaPin < 0 || imuCfg.sclPin < 0 ||
        imuCfg.mpu6050Address < 0x03 || imuCfg.mpu6050Address > 0x77 ||
        imuCfg.barometerAddress < 0x03 || imuCfg.barometerAddress > 0x77) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Некоректні I2C-піни або адреси датчиків";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    bool rebootRequired = false;
    bool imuRebootRequired = false;
    if (!imuSensor.applyConfig(imuCfg, imuRebootRequired)) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Не вдалося зберегти налаштування IMU";
        String res;
        serializeJson(errDoc, res);
        server.send(500, "application/json", res);
        return;
    }
    rebootRequired = imuRebootRequired;
    bool motionRebootRequired = false;
    if (motionCtrl.applyConfig(cfg, motionRebootRequired)) {
        rebootRequired = rebootRequired || motionRebootRequired;
        if (rebootRequired) {
            wifiMgr.scheduleRestart(1500);
        }

        JsonDocument respDoc;
        respDoc["status"] = "ok";
        respDoc["message"] = rebootRequired ? "Апаратні або I2C-параметри змінено. Контролер перезавантажується..."
                                            : "Налаштування столу успішно застосовано";
        respDoc["reboot_required"] = rebootRequired;
        respDoc["gear_ratio"] = cfg.getGearRatio();
        respDoc["steps_per_degree"] = cfg.getStepsPerDegree();

        String res;
        serializeJson(respDoc, res);
        server.send(200, "application/json", res);
    } else {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Не вдалося застосувати налаштування";
        String res;
        serializeJson(errDoc, res);
        server.send(500, "application/json", res);
    }
}

void TableWebServer::handleWiFiConfig() {
    sendCorsHeaders();
    WiFiSettings cfg = wifiMgr.getSettings();

    JsonDocument doc;
    doc["status"] = "ok";
    doc["mode"] = wifiMgr.getModeStr();
    doc["ip"] = wifiMgr.getIPAddress();
    doc["connected"] = wifiMgr.isConnectedSTA();
    doc["current_ssid"] = wifiMgr.getCurrentSSID();
    doc["sta_ssid"] = cfg.staSSID;
    doc["ap_ssid"] = cfg.apSSID;

    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleWiFiScan() {
    sendCorsHeaders();
    JsonDocument doc;
    doc["status"] = "ok";
    JsonArray networks = doc["networks"].to<JsonArray>();
    wifiMgr.scanNetworks(networks);

    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleWiFiSave() {
    sendCorsHeaders();

    if (!server.hasArg("plain")) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Відсутнє тіло запиту";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    JsonDocument reqDoc;
    DeserializationError err = deserializeJson(reqDoc, server.arg("plain"));
    if (err) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Некоректний формат JSON";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    String staSSID = reqDoc["sta_ssid"] | "";
    String staPass = reqDoc["sta_pass"] | "";
    String apSSID = reqDoc["ap_ssid"] | "";
    String apPass = reqDoc["ap_pass"] | "";

    // Пароль власної точки доступу повинен бути >= 8 символів або порожнім
    if (apPass.length() > 0 && apPass.length() < 8) {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Пароль точки доступу має містити щонайменше 8 символів або бути порожнім";
        String res;
        serializeJson(errDoc, res);
        server.send(400, "application/json", res);
        return;
    }

    if (wifiMgr.saveSettings(staSSID, staPass, apSSID, apPass)) {
        wifiMgr.scheduleRestart(1500);

        JsonDocument respDoc;
        respDoc["status"] = "ok";
        respDoc["message"] = "Налаштування Wi-Fi збережено. Контролер перезавантажується...";
        String res;
        serializeJson(respDoc, res);
        server.send(200, "application/json", res);
    } else {
        JsonDocument errDoc;
        errDoc["status"] = "error";
        errDoc["error"] = "Не вдалося зберегти налаштування у пам'ять NVS";
        String res;
        serializeJson(errDoc, res);
        server.send(500, "application/json", res);
    }
}

void TableWebServer::handleWiFiReset() {
    sendCorsHeaders();
    if (wifiMgr.resetSettings()) {
        wifiMgr.scheduleRestart(1500);

        JsonDocument doc;
        doc["status"] = "ok";
        doc["message"] = "Налаштування мережі скинуто до вихідних. Перезавантаження...";
        String res;
        serializeJson(doc, res);
        server.send(200, "application/json", res);
    } else {
        JsonDocument doc;
        doc["status"] = "error";
        doc["error"] = "Не вдалося скинути налаштування";
        String res;
        serializeJson(doc, res);
        server.send(500, "application/json", res);
    }
}

void TableWebServer::handleNotFound() {
    sendCorsHeaders();
    JsonDocument doc;
    doc["status"] = "error";
    doc["error"] = "Ендпоінт не знайдено";
    String res;
    serializeJson(doc, res);
    server.send(404, "application/json", res);
}

// =============================================================================
// ОБРОБНИКИ ПЛАТФОРМИ НАХИЛУ (ПРОКСІ ДО HTTP API ПЛАТИ НАХИЛУ ПО Wi-Fi)
// =============================================================================

// Відповідь з помилкою у форматі {"status":"error","error":...}
void TableWebServer::sendTiltError(int code, const char* message) {
    JsonDocument doc;
    doc["status"] = "error";
    doc["error"] = message;
    String res;
    serializeJson(doc, res);
    server.send(code, "application/json", res);
}

void TableWebServer::handleTiltStatus() {
    sendCorsHeaders();
    String ip = platformLink.getIp();
    if (ip.length() == 0) {
        server.send(200, "application/json",
                    "{\"status\":\"error\",\"connected\":false,\"ip\":\"\",\"error\":\"IP плати нахилу не задано\"}");
        return;
    }

    bool connected = platformLink.isConnected();
    String cached = platformLink.getCachedStatus();
    JsonDocument doc;
    if (cached.length() == 0 || deserializeJson(doc, cached) || !doc.is<JsonObject>()) {
        doc.clear();
        doc["status"] = "error";
        doc["error"] = "Плата нахилу не відповідає";
    }
    doc["connected"] = connected;
    doc["ip"] = ip;
    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleTiltGetConfig() {
    sendCorsHeaders();
    String ip = platformLink.getIp();
    JsonDocument doc;
    doc["status"] = "ok";
    doc["ip"] = ip;
    doc["configured"] = ip.length() > 0;
    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

void TableWebServer::handleTiltDiscover() {
    sendCorsHeaders();
    String foundIp, error;
    if (!platformLink.discover(foundIp, error)) {
        sendTiltError(404, error.c_str());
        return;
    }
    JsonDocument doc;
    doc["status"] = "ok";
    doc["ip"] = foundIp;
    doc["message"] = "Плату нахилу знайдено: " + foundIp;
    String out;
    serializeJson(doc, out);
    server.send(200, "application/json", out);
}

void TableWebServer::handleTiltSaveConfig() {
    sendCorsHeaders();
    if (!server.hasArg("plain")) {
        sendTiltError(400, "Відсутнє тіло запиту");
        return;
    }
    JsonDocument reqDoc;
    if (deserializeJson(reqDoc, server.arg("plain")) || !reqDoc.is<JsonObject>()) {
        sendTiltError(400, "Некоректний формат JSON");
        return;
    }
    String ip = reqDoc["ip"] | "";
    String error;
    if (!platformLink.setIp(ip, error)) {
        sendTiltError(400, error.c_str());
        return;
    }
    JsonDocument doc;
    doc["status"] = "ok";
    doc["ip"] = platformLink.getIp();
    doc["message"] = platformLink.getIp().length() > 0
                         ? "IP плати нахилу збережено"
                         : "IP плати нахилу очищено";
    String res;
    serializeJson(doc, res);
    server.send(200, "application/json", res);
}

// Пересилає cmd на POST /api/cmd плати нахилу.
// force = true пропускає перевірку "плата на зв'язку" (використовується для STOP).
void TableWebServer::forwardTiltCmd(JsonDocument& cmd, const char* okMessage, bool force) {
    sendCorsHeaders();
    if (!platformLink.isConfigured()) {
        sendTiltError(503, "IP плати нахилу не задано");
        return;
    }
    if (!force && !platformLink.isConnected()) {
        sendTiltError(503, "Плата нахилу не відповідає");
        return;
    }

    String body;
    serializeJson(cmd, body);
    int code = 0;
    String resp;
    if (!platformLink.request("POST", "/api/cmd", &body, code, resp)) {
        sendTiltError(503, "Плата нахилу недоступна за мережею");
        return;
    }
    if (code == 200) {
        JsonDocument doc;
        doc["status"] = "ok";
        doc["message"] = okMessage;
        String res;
        serializeJson(doc, res);
        server.send(200, "application/json", res);
        return;
    }
    // Помилка самої плати нахилу: передаємо її код і тіло без змін
    if (resp.length() == 0) {
        sendTiltError(code, "Плата нахилу повернула помилку");
        return;
    }
    server.send(code, "application/json", resp);
}

void TableWebServer::handleTiltCmd() {
    sendCorsHeaders();
    if (!server.hasArg("plain")) {
        sendTiltError(400, "Відсутнє тіло запиту");
        return;
    }
    JsonDocument doc;
    if (deserializeJson(doc, server.arg("plain")) || !doc.is<JsonObject>() || !doc["cmd"].is<const char*>()) {
        sendTiltError(400, "Очікується JSON з полем cmd");
        return;
    }
    bool isStop = strcmp(doc["cmd"].as<const char*>(), "stop") == 0;
    forwardTiltCmd(doc, "Команду нахилу надіслано", isStop);
}

void TableWebServer::handleTiltMove() {
    sendCorsHeaders();
    JsonDocument in;
    if (server.hasArg("plain")) {
        if (deserializeJson(in, server.arg("plain"))) {
            sendTiltError(400, "Некоректний формат JSON");
            return;
        }
    }
    JsonDocument cmd;
    cmd["cmd"] = "move";
    cmd["angle"] = in["angle"] | 0.0f;
    cmd["speed"] = in["speed"] | 0.0f;
    cmd["relative"] = in["relative"] | false;
    forwardTiltCmd(cmd, "Команду нахилу надіслано");
}

void TableWebServer::handleTiltHome() {
    JsonDocument cmd;
    cmd["cmd"] = "home";
    forwardTiltCmd(cmd, "Пошук крайньої точки запущено");
}

void TableWebServer::handleTiltStop() {
    JsonDocument cmd;
    cmd["cmd"] = "stop";
    forwardTiltCmd(cmd, "Нахил зупинено", true);
}

void TableWebServer::handleTiltZero() {
    JsonDocument cmd;
    cmd["cmd"] = "zero";
    forwardTiltCmd(cmd, "Нульову точку двигуна встановлено");
}

void TableWebServer::handleTiltGyroZero() {
    JsonDocument cmd;
    cmd["cmd"] = "gyro_zero";
    forwardTiltCmd(cmd, "Нуль гіроскопа збережено в NVS пам'ять");
}

void TableWebServer::handleTiltGyroCalibrate() {
    JsonDocument cmd;
    cmd["cmd"] = "gyro_cal";
    forwardTiltCmd(cmd, "Калібрування гіроскопа запущено");
}

void TableWebServer::handleTiltHold() {
    JsonDocument in;
    if (server.hasArg("plain")) {
        deserializeJson(in, server.arg("plain"));
    }
    JsonDocument cmd;
    cmd["cmd"] = "hold";
    cmd["enabled"] = in["enabled"] | false;
    cmd["target"] = in["target"] | 0.0f;
    forwardTiltCmd(cmd, "Режим стабілізації оновлено");
}

// Синхронний GET/POST на /api/settings плати нахилу
void TableWebServer::handleTiltGetSettings() {
    sendCorsHeaders();
    int code = 0;
    String resp;
    if (!platformLink.isConfigured()) {
        sendTiltError(503, "IP плати нахилу не задано");
        return;
    }
    if (!platformLink.request("GET", "/api/settings", nullptr, code, resp) || code != 200) {
        sendTiltError(503, "Плата нахилу недоступна за мережею");
        return;
    }
    server.send(200, "application/json", resp);
}

void TableWebServer::handleTiltSaveSettings() {
    sendCorsHeaders();
    if (!server.hasArg("plain")) {
        sendTiltError(400, "Відсутнє тіло запиту");
        return;
    }
    if (!platformLink.isConfigured()) {
        sendTiltError(503, "IP плати нахилу не задано");
        return;
    }
    String body = server.arg("plain");
    int code = 0;
    String resp;
    if (!platformLink.request("POST", "/api/settings", &body, code, resp)) {
        sendTiltError(503, "Плата нахилу недоступна за мережею");
        return;
    }
    if (code == 200) {
        JsonDocument doc;
        doc["status"] = "ok";
        doc["message"] = "Налаштування збережено на платі нахилу";
        String res;
        serializeJson(doc, res);
        server.send(200, "application/json", res);
        return;
    }
    if (resp.length() == 0) {
        sendTiltError(code, "Плата нахилу повернула помилку");
        return;
    }
    server.send(code, "application/json", resp);
}
