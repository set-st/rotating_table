#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>

class TableWebServer {
public:
    TableWebServer();
    void begin();
    void handleClient();

private:
    WebServer server;

    void setupRoutes();
    void sendCorsHeaders();

    // Обробники маршрутів HTTP API
    void handleRoot();
    void handleStatus();
    void handleHome();
    void handleMove();
    void handleStop();
    void handleZero();
    // Налаштування кінцевика та параметрів столу
    void handleGetSettings();
    void handleSaveSettings();
    void handleImuScan();
    void handleImuCalibrate();
    void handleImuZero();
    void handleAutomaticStart();
    void handleAutomaticStop();
    void handleOtaLatest();
    void handleOtaUpdate();

    // Налаштування Wi-Fi
    void handleWiFiConfig();
    void handleWiFiScan();
    void handleWiFiSave();
    void handleWiFiReset();

    // Платформа нахилу: проксі до її HTTP API (IP задається тут же)
    void handleTiltStatus();
    void handleTiltGetConfig();
    void handleTiltSaveConfig();
    void handleTiltDiscover();
    void handleTiltCmd();
    void handleTiltMove();
    void handleTiltHome();
    void handleTiltStop();
    void handleTiltZero();
    void handleTiltGyroZero();
    void handleTiltGyroCalibrate();
    void handleTiltHold();
    void handleTiltGetSettings();
    void handleTiltSaveSettings();
    // Надсилає cmd на плату нахилу і віддає відповідь клієнту
    void forwardTiltCmd(JsonDocument& cmd, const char* okMessage, bool force = false);
    void sendTiltError(int code, const char* message);

    void handleNotFound();
    void handleOptions();
};

extern TableWebServer webServer;
