#pragma once
#include <Arduino.h>
#include <AccelStepper.h>
#include "tilt_config.h"
#include "tilt_protocol.h"

// Запити до гіроскопа, які виконує лише задача керування (через update())
enum TiltGyroRequest {
    TILT_GYRO_REQ_NONE,
    TILT_GYRO_REQ_ZERO,
    TILT_GYRO_REQ_CAL
};

class TiltController {
public:
    TiltController();
    ~TiltController();

    bool begin();
    // Викликається з окремої задачі керування (I2C гіроскопа + контур утримання)
    void update();

    // Команди руху
    bool moveTo(float angleDeg, float speedDegS = 0.0f, bool relative = false);
    bool startHoming(bool moveToStartupTarget = false);
    void emergencyStop();

    // Ручне виставлення в нуль
    void setZero();
    // Запам'ятати поточний програмний кут як ціль після homing (зберігається в NVS)
    bool setHomeTargetHere();

    // Скидання гіроскопа та збереження в енергонезалежну пам'ять.
    // Викликати ТІЛЬКИ із задачі керування; з HTTP використовувати requestGyro*().
    bool resetGyroZero();
    bool calibrateGyro();

    // Потокобезпечні запити (можна з HTTP-обробника); виконуються в update()
    void requestGyroZero();
    void requestGyroCal();

    // Увімкнення / вимкнення режиму утримання положення за гіроскопом
    void setHoldActive(bool active, float targetAngle = 0.0f);
    bool isHoldActive() const { return holdActive; }

    // Кінцевик
    bool isEndstopPressed();

    // Стан та конфігурація
    TiltStatus getStatus();
    TiltHardwareConfig getConfig() const;
    bool applyConfig(const TiltHardwareConfig& newCfg, bool& rebootRequired);

    void setDriverEnabled(bool enable);

private:
    AccelStepper stepper;
    TaskHandle_t motionTaskHandle;
    SemaphoreHandle_t mutex;

    TiltHardwareConfig cfg;
    float currentStepsPerDegree;

    volatile TiltState state;
    volatile bool isHomed;
    volatile float currentAngleDeg;
    volatile float targetAngleDeg;
    volatile float requestedSpeedDegS;
    volatile bool holdActive;
    volatile float holdTargetDeg;
    volatile TiltGyroRequest gyroRequest;
    bool postHomingActionPending;

    uint32_t endstopTriggerStartTime;
    char lastError[64];

    // Підкроки Homing
    enum TiltHomingStep {
        THOME_FAST,
        THOME_BACKOFF,
        THOME_SLOW,
        THOME_COMPLETE
    };
    TiltHomingStep homingStep;
    uint32_t homingStartTime;

    static void motionTaskEntry(void* parameter);
    void motionLoop();

    long degToSteps(float deg) const;
    float stepsToDeg(long steps) const;
    void setState(TiltState newState, const char* errorMsg = nullptr);

    void loadConfig();
    void saveConfig();
    void applyKinematics();
};

extern TiltController tiltCtrl;
