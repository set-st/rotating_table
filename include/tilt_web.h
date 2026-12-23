#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>

// HTTP-сервер платформи нахилу: адмін-сторінка, API статусу/налаштувань/команд,
// Wi-Fi та OTA. Обробники НЕ роблять I2C/IMU-операцій: гіроскопні команди
// лише ставлять запит, який виконує задача керування (tiltCtrl.update()).
class TiltWebServer {
public:
    TiltWebServer();
    void begin();
    void handleClient();

private:
    WebServer server;

    void route(const char* path, HTTPMethod method, void (TiltWebServer::*handler)());
    void sendJson(int code, const JsonDocument& doc);
    void sendError(int code, const char* message);
    bool readBody(JsonDocument& doc);
    void sendCorsHeaders();

    void handleRoot();
    void handleStatus();
    void handleGetSettings();
    void handleSaveSettings();
    void handleCommand();
    void handleWiFiConfig();
    void handleWiFiScan();
    void handleWiFiSave();
    void handleWiFiReset();
    void handleOtaLatest();
    void handleOtaUpdate();
    void handleNotFound();
};

extern TiltWebServer tiltWeb;
