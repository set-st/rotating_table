#include "tilt_controller.h"
#include "tilt_imu.h"
#include <Preferences.h>
#include <math.h>

static const char* NVS_TILT_CFG_NS = "tilt_cfg";
TiltController tiltCtrl;

// Захист читання/скидання запиту гіроскопа між HTTP-задачею та задачею керування
static portMUX_TYPE gyroRequestMux = portMUX_INITIALIZER_UNLOCKED;

TiltController::TiltController()
    : stepper(AccelStepper::DRIVER, 18, 19),
      motionTaskHandle(nullptr), mutex(nullptr),
      currentStepsPerDegree(1.0f),
      state(TILT_STATE_IDLE), isHomed(false),
      currentAngleDeg(0.0f), targetAngleDeg(0.0f),
      requestedSpeedDegS(0.0f), holdActive(false), holdTargetDeg(0.0f),
      postHomingActionPending(false),
      gyroRequest(TILT_GYRO_REQ_NONE),
      endstopTriggerStartTime(0),
      homingStep(THOME_FAST), homingStartTime(0) {
    memset(lastError, 0, sizeof(lastError));
}

TiltController::~TiltController() {
    if (motionTaskHandle) {
        vTaskDelete(motionTaskHandle);
    }
    if (mutex) {
        vSemaphoreDelete(mutex);
    }
}

void TiltController::loadConfig() {
    Preferences prefs;
    if (!prefs.begin(NVS_TILT_CFG_NS, false)) return;

    cfg.pinStep = prefs.getInt("step", cfg.pinStep);
    cfg.pinDir = prefs.getInt("dir", cfg.pinDir);
    cfg.pinEnable = prefs.getInt("enable", cfg.pinEnable);
    cfg.stepActiveLow = prefs.getBool("step_low", cfg.stepActiveLow);
    cfg.dirPositiveHigh = prefs.getBool("dir_high", cfg.dirPositiveHigh);
    cfg.enableActiveHigh = prefs.getBool("ena_high", cfg.enableActiveHigh);

    cfg.pinEndstop = prefs.getInt("endstop", cfg.pinEndstop);
    cfg.endstopInverted = prefs.getBool("endstop_inv", cfg.endstopInverted);
    cfg.endstopDebounceMs = prefs.getUInt("debounce", cfg.endstopDebounceMs);

    cfg.pinSda = prefs.getInt("sda", cfg.pinSda);
    cfg.pinScl = prefs.getInt("scl", cfg.pinScl);
    cfg.mpuAddress = prefs.getUChar("mpu_addr", cfg.mpuAddress);
    cfg.tiltAxis = prefs.getInt("axis", cfg.tiltAxis);
    cfg.holdDeadband = prefs.getFloat("deadband", cfg.holdDeadband);
    cfg.holdKp = prefs.getFloat("hold_kp", cfg.holdKp);

    cfg.stepsPerRev = prefs.getFloat("spr", cfg.stepsPerRev);
    cfg.microsteps = prefs.getFloat("micro", cfg.microsteps);
    cfg.gearRatio = prefs.getFloat("gear", cfg.gearRatio);
    const uint8_t kinematicsVersion = prefs.getUChar("kin_ver", 0);
    if (kinematicsVersion == 0 && cfg.gearRatio == 4.0f) {
        cfg.gearRatio = 3.0f;
    }
    prefs.putFloat("gear", cfg.gearRatio);
    prefs.putUChar("kin_ver", 1);

    cfg.defaultSpeed = prefs.getFloat("def_spd", cfg.defaultSpeed);
    cfg.maxSpeed = prefs.getFloat("max_spd", cfg.maxSpeed);
    cfg.acceleration = prefs.getFloat("accel", cfg.acceleration);
    cfg.minAngle = prefs.getFloat("min_ang", cfg.minAngle);
    cfg.maxAngle = prefs.getFloat("max_ang", cfg.maxAngle);

    cfg.homingDirection = prefs.getInt("h_dir", cfg.homingDirection);
    cfg.homingFastSpeed = prefs.getFloat("h_fast", cfg.homingFastSpeed);
    cfg.homingSlowSpeed = prefs.getFloat("h_slow", cfg.homingSlowSpeed);
    cfg.homingBackoffDeg = prefs.getFloat("h_back", cfg.homingBackoffDeg);
    cfg.autoHomeOnBoot = prefs.getBool("autohome", cfg.autoHomeOnBoot);
    cfg.homeToTarget = prefs.getBool("home_tgt", cfg.homeToTarget);
    cfg.homeTargetAngle = prefs.getFloat("home_ang", cfg.homeTargetAngle);
    cfg.homeTargetAngle = prefs.getFloat("home_target", cfg.homeTargetAngle);

    prefs.end();
}

void TiltController::saveConfig() {
    Preferences prefs;
    if (!prefs.begin(NVS_TILT_CFG_NS, false)) return;

    prefs.putInt("step", cfg.pinStep);
    prefs.putInt("dir", cfg.pinDir);
    prefs.putInt("enable", cfg.pinEnable);
    prefs.putBool("step_low", cfg.stepActiveLow);
    prefs.putBool("dir_high", cfg.dirPositiveHigh);
    prefs.putBool("ena_high", cfg.enableActiveHigh);

    prefs.putInt("endstop", cfg.pinEndstop);
    prefs.putBool("endstop_inv", cfg.endstopInverted);
    prefs.putUInt("debounce", cfg.endstopDebounceMs);

    prefs.putInt("sda", cfg.pinSda);
    prefs.putInt("scl", cfg.pinScl);
    prefs.putUChar("mpu_addr", cfg.mpuAddress);
    prefs.putInt("axis", cfg.tiltAxis);
    prefs.putFloat("deadband", cfg.holdDeadband);
    prefs.putFloat("hold_kp", cfg.holdKp);

    prefs.putFloat("spr", cfg.stepsPerRev);
    prefs.putFloat("micro", cfg.microsteps);
    prefs.putFloat("gear", cfg.gearRatio);
    prefs.putUChar("kin_ver", 1);

    prefs.putFloat("def_spd", cfg.defaultSpeed);
    prefs.putFloat("max_spd", cfg.maxSpeed);
    prefs.putFloat("accel", cfg.acceleration);
    prefs.putFloat("min_ang", cfg.minAngle);
    prefs.putFloat("max_ang", cfg.maxAngle);

    prefs.putInt("h_dir", cfg.homingDirection);
    prefs.putFloat("h_fast", cfg.homingFastSpeed);
    prefs.putFloat("h_slow", cfg.homingSlowSpeed);
    prefs.putFloat("h_back", cfg.homingBackoffDeg);
    prefs.putBool("autohome", cfg.autoHomeOnBoot);
    prefs.putBool("home_tgt", cfg.homeToTarget);
    prefs.putFloat("home_ang", cfg.homeTargetAngle);
    prefs.putFloat("home_target", cfg.homeTargetAngle);

    prefs.end();
}

long TiltController::degToSteps(float deg) const {
    return lroundf(deg * currentStepsPerDegree);
}

float TiltController::stepsToDeg(long steps) const {
    if (currentStepsPerDegree == 0.0f) return 0.0f;
    return static_cast<float>(steps) / currentStepsPerDegree;
}

void TiltController::setState(TiltState newState, const char* errorMsg) {
    state = newState;
    if (errorMsg) {
        strncpy(lastError, errorMsg, sizeof(lastError) - 1);
        lastError[sizeof(lastError) - 1] = '\0';
    } else if (newState == TILT_STATE_IDLE) {
        lastError[0] = '\0';
    }
}

bool TiltController::isEndstopPressed() {
    if (cfg.pinEndstop < 0) return false;
    const int raw = digitalRead(cfg.pinEndstop);
    const bool active = cfg.endstopInverted ? (raw == HIGH) : (raw == LOW);

    if (active) {
        if (endstopTriggerStartTime == 0) {
            endstopTriggerStartTime = millis();
        }
        if (millis() - endstopTriggerStartTime >= cfg.endstopDebounceMs) {
            return true;
        }
    } else {
        endstopTriggerStartTime = 0;
    }
    return false;
}

void TiltController::applyKinematics() {
    currentStepsPerDegree = cfg.getStepsPerDegree();
    if (currentStepsPerDegree <= 0.0f) currentStepsPerDegree = 1.0f;

    stepper.setMaxSpeed(cfg.maxSpeed * currentStepsPerDegree);
    stepper.setAcceleration(cfg.acceleration * currentStepsPerDegree);
}

bool TiltController::begin() {
    loadConfig();

    mutex = xSemaphoreCreateMutex();
    if (!mutex) {
        Serial.println("[Tilt Ctrl] Помилка створення м'ютексу!");
        return false;
    }

    // Налаштування піна кінцевика
    if (cfg.pinEndstop >= 0) {
        pinMode(cfg.pinEndstop, INPUT_PULLUP);
    }

    // Налаштування крокового двигуна через оптоізольований драйвер (Active-LOW)
    stepper = AccelStepper(AccelStepper::DRIVER, cfg.pinStep, cfg.pinDir);
    stepper.setPinsInverted(!cfg.dirPositiveHigh, cfg.stepActiveLow, !cfg.enableActiveHigh);

    if (cfg.pinEnable >= 0) {
        stepper.setEnablePin(cfg.pinEnable);
        stepper.enableOutputs();
    }

    applyKinematics();

    // Запуск фонового високопріоритетного завдання FreeRTOS для генерації імпульсів
    BaseType_t result = xTaskCreatePinnedToCore(
        motionTaskEntry,
        "TiltMotionTask",
        4096,
        this,
        configMAX_PRIORITIES - 1,
        &motionTaskHandle,
        1
    );

    if (result != pdPASS) {
        Serial.println("[Tilt Ctrl] Помилка запуску фонового завдання FreeRTOS!");
        return false;
    }

    Serial.printf("[Tilt Ctrl] Ініціалізація успішна: STEP=%d, DIR=%d, ENA=%d (StepLow=%d, EnaHigh=%d)\n",
                  cfg.pinStep, cfg.pinDir, cfg.pinEnable, cfg.stepActiveLow, cfg.enableActiveHigh);
    return true;
}

void TiltController::setDriverEnabled(bool enable) {
    if (cfg.pinEnable < 0) return;
    if (enable) {
        stepper.enableOutputs();
    } else {
        stepper.disableOutputs();
    }
}

bool TiltController::moveTo(float angleDeg, float speedDegS, bool relative) {
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;

    if (state == TILT_STATE_HOMING) {
        xSemaphoreGive(mutex);
        return false;
    }

    holdActive = false; // Звичайний рух вимикає активне утримання за гіроскопом
    stepper.enableOutputs();

    const float baseAngle = isHomed ? currentAngleDeg : 0.0f;
    float finalAngle = relative ? (baseAngle + angleDeg) : angleDeg;

    // Обмеження допустимих кутів нахилу
    finalAngle = constrain(finalAngle, cfg.minAngle, cfg.maxAngle);

    currentAngleDeg = finalAngle;
    targetAngleDeg = finalAngle;
    requestedSpeedDegS = (speedDegS > 0.0f) ? min(speedDegS, cfg.maxSpeed) : cfg.defaultSpeed;

    stepper.setMaxSpeed(requestedSpeedDegS * currentStepsPerDegree);
    stepper.moveTo(degToSteps(targetAngleDeg));

    setState(TILT_STATE_MOVING);
    xSemaphoreGive(mutex);
    return true;
}

bool TiltController::startHoming(bool moveToStartupTarget) {
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;

    if (state == TILT_STATE_HOMING) {
        xSemaphoreGive(mutex);
        return false;
    }

    holdActive = false;
    postHomingActionPending = moveToStartupTarget;
    homingStep = THOME_FAST;
    homingStartTime = millis();
    stepper.enableOutputs();

    // Задаємо рух у напрямку кінцевика з великим запасом
    stepper.setMaxSpeed(cfg.homingFastSpeed * currentStepsPerDegree);
    const long travel = degToSteps(fabs(cfg.maxAngle - cfg.minAngle) * 2.0f);
    stepper.moveTo(stepper.currentPosition() + (cfg.homingDirection * travel));

    setState(TILT_STATE_HOMING);
    xSemaphoreGive(mutex);
    Serial.println("[Tilt Ctrl] Запуск процедури калібрування до крайньої точки (Homing)...");
    return true;
}

void TiltController::emergencyStop() {
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        holdActive = false;
        postHomingActionPending = false;
        stepper.stop();
        setState(TILT_STATE_STOPPED, "Зупинено користувачем");
        xSemaphoreGive(mutex);
    }
}

bool TiltController::setHomeTargetHere() {
    float angle = 0.0f;
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) != pdTRUE) return false;
    angle = constrain(currentAngleDeg, cfg.minAngle, cfg.maxAngle);
    cfg.homeTargetAngle = angle;
    xSemaphoreGive(mutex);
    saveConfig();
    Serial.printf("[Tilt Ctrl] Ціль після homing збережено: %.2f°\n", angle);
    return true;
}

void TiltController::setZero() {
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        stepper.setCurrentPosition(0);
        currentAngleDeg = 0.0f;
        targetAngleDeg = 0.0f;
        isHomed = true;
        setState(TILT_STATE_IDLE);
        xSemaphoreGive(mutex);
        Serial.println("[Tilt Ctrl] Позицію крокового двигуна встановлено в 0.0°");
    }
}

bool TiltController::resetGyroZero() {
    bool ok = tiltImu.zeroOrientation();
    if (ok) {
        if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            holdTargetDeg = 0.0f;
            xSemaphoreGive(mutex);
        }
    }
    return ok;
}

bool TiltController::calibrateGyro() {
    return tiltImu.calibrateGyro(500);
}

void TiltController::requestGyroZero() {
    portENTER_CRITICAL(&gyroRequestMux);
    gyroRequest = TILT_GYRO_REQ_ZERO;
    portEXIT_CRITICAL(&gyroRequestMux);
}

void TiltController::requestGyroCal() {
    portENTER_CRITICAL(&gyroRequestMux);
    gyroRequest = TILT_GYRO_REQ_CAL;
    portEXIT_CRITICAL(&gyroRequestMux);
}

void TiltController::setHoldActive(bool active, float targetAngle) {
    if (!TILT_GYRO_LEVELING_ENABLED) {
        // Вирівнювання за гіроскопом вимкнено: утримання не вмикаємо
        if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
            holdActive = false;
            xSemaphoreGive(mutex);
        }
        if (active) {
            Serial.println("[Tilt Ctrl] Утримання за гіроскопом вимкнено в прошивці; команду проігноровано.");
        }
        return;
    }
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(100)) == pdTRUE) {
        holdActive = active;
        holdTargetDeg = targetAngle;
        if (active && state != TILT_STATE_HOMING) {
            setState(TILT_STATE_HOLDING);
        } else if (!active && state == TILT_STATE_HOLDING) {
            setState(TILT_STATE_IDLE);
        }
        xSemaphoreGive(mutex);
    }
}

void TiltController::motionTaskEntry(void* parameter) {
    TiltController* self = static_cast<TiltController*>(parameter);
    for (;;) {
        self->motionLoop();
        vTaskDelay(pdMS_TO_TICKS(1));
    }
}

void TiltController::motionLoop() {
    if (xSemaphoreTake(mutex, 0) != pdTRUE) return;

    const bool endstopPressed = isEndstopPressed();

    // 1. Обробка процедури Homing
    if (state == TILT_STATE_HOMING) {
        if (millis() - homingStartTime > 45000) { // 45 секунд таймаут
            stepper.stop();
            setState(TILT_STATE_ERROR, "Таймаут пошуку крайньої точки");
            xSemaphoreGive(mutex);
            return;
        }

        switch (homingStep) {
            case THOME_FAST:
                if (endstopPressed) {
                    stepper.setCurrentPosition(0);
                    currentAngleDeg = 0.0f;
                    targetAngleDeg = 0.0f;
                    // Відкат від кінцевика у зворотному напрямку
                    homingStep = THOME_BACKOFF;
                    stepper.setMaxSpeed(cfg.homingSlowSpeed * currentStepsPerDegree);
                    stepper.moveTo(degToSteps(-cfg.homingDirection * cfg.homingBackoffDeg));
                } else {
                    stepper.run();
                }
                break;

            case THOME_BACKOFF:
                stepper.run();
                if (stepper.distanceToGo() == 0) {
                    // Повільний повторний точний підхід
                    homingStep = THOME_SLOW;
                    stepper.setMaxSpeed(cfg.homingSlowSpeed * currentStepsPerDegree);
                    stepper.moveTo(degToSteps(cfg.homingDirection * (cfg.homingBackoffDeg * 2.0f)));
                }
                break;

            case THOME_SLOW:
                if (endstopPressed) {
                    stepper.stop();
                    // Встановлюємо координату як крайню точку або 0
                    stepper.setCurrentPosition(degToSteps(cfg.minAngle));
                    currentAngleDeg = cfg.minAngle;
                    targetAngleDeg = cfg.minAngle;
                    isHomed = true;
                    homingStep = THOME_COMPLETE;
                    Serial.println("[Tilt Ctrl] Калібрування крайньої точки успішно завершено!");
                    if (postHomingActionPending) {
                        postHomingActionPending = false;
                        if (!TILT_GYRO_LEVELING_ENABLED) {
                            // Після homing без вирівнювання: платформа стоїть на концевику й чекає команди
                            if (cfg.homeToTarget) {
                                // Рух у заданий кут кроками (без гіроскопа)
                                const float startupAngle = constrain(cfg.homeTargetAngle, cfg.minAngle, cfg.maxAngle);
                                currentAngleDeg = stepsToDeg(stepper.currentPosition());
                                targetAngleDeg = startupAngle;
                                requestedSpeedDegS = cfg.defaultSpeed;
                                stepper.setMaxSpeed(cfg.defaultSpeed * currentStepsPerDegree);
                                stepper.moveTo(degToSteps(startupAngle));
                                setState(TILT_STATE_MOVING);
                                Serial.printf("[Tilt Ctrl] Homing завершено; рух у кут %.2f° (без гіроскопа).\n", startupAngle);
                            } else {
                                setState(TILT_STATE_IDLE);
                                Serial.println("[Tilt Ctrl] Homing завершено; вирівнювання за гіроскопом вимкнено.");
                            }
                        } else if (tiltImu.hasZeroOrientation()) {
                            if (!tiltImu.isConnected()) {
                                setState(TILT_STATE_ERROR,
                                         "Збережено нуль IMU, але гіроскоп недоступний; вирівнювання пропущено");
                                Serial.println("[Tilt Ctrl] Автовирівнювання скасовано: збережений нуль IMU є, але датчик недоступний.");
                            } else {
                                holdTargetDeg = 0.0f;
                                targetAngleDeg = 0.0f;
                                holdActive = true;
                                setState(TILT_STATE_HOLDING);
                                Serial.println("[Tilt Ctrl] Після homing увімкнено вирівнювання за збереженим нулем гіроскопа (0°).");
                            }
                        } else {
                            // Горизонт задається лише нулем гіроскопа. Без нуля рух не запускаємо,
                            // щоб платформа не стала в довільний кут замість горизонту.
                            setState(TILT_STATE_ERROR,
                                     "Нуль гіроскопа не збережено; вирівнювання в горизонт пропущено");
                            Serial.println("[Tilt Ctrl] Після homing вирівнювання скасовано: нуль гіроскопа не збережено. Виставте платформу в горизонт і збережіть нуль.");
                        }
                    } else {
                        setState(TILT_STATE_IDLE);
                    }
                } else {
                    stepper.run();
                }
                break;

            case THOME_COMPLETE:
                break;
        }
        xSemaphoreGive(mutex);
        return;
    }

    // 2. Безпека: перевірка кінцевика під час руху та утримання
    if ((state == TILT_STATE_MOVING || state == TILT_STATE_HOLDING) && endstopPressed) {
        // Рух у бік кінцевика (звичайний або утримання) — негайна зупинка і вимкнення утримання
        const long dist = stepper.distanceToGo();
        if ((cfg.homingDirection < 0 && dist < 0) || (cfg.homingDirection > 0 && dist > 0)) {
            stepper.stop();
            holdActive = false;
            setState(TILT_STATE_STOPPED, "Спрацював кінцевик крайньої точки!");
            xSemaphoreGive(mutex);
            return;
        }
    }

    // 3. Звичайний рух
    if (state == TILT_STATE_MOVING) {
        stepper.run();
        if (stepper.distanceToGo() == 0) {
            currentAngleDeg = stepsToDeg(stepper.currentPosition());
            targetAngleDeg = currentAngleDeg;
            setState(TILT_STATE_IDLE);
        }
    } else if (state == TILT_STATE_HOLDING) {
        stepper.run();
        currentAngleDeg = stepsToDeg(stepper.currentPosition());
    }

    xSemaphoreGive(mutex);
}

void TiltController::update() {
    // Запит гіроскопа з HTTP: I2C-операції виконуються тільки тут, у задачі керування
    TiltGyroRequest req;
    portENTER_CRITICAL(&gyroRequestMux);
    req = gyroRequest;
    gyroRequest = TILT_GYRO_REQ_NONE;
    portEXIT_CRITICAL(&gyroRequestMux);
    if (req == TILT_GYRO_REQ_ZERO) {
        resetGyroZero();
    } else if (req == TILT_GYRO_REQ_CAL) {
        calibrateGyro();
    }

    tiltImu.update();

    // 4. Закритий контур: Підтримання положення за гіроскопом (Stabilization Loop)
    if (!holdActive) return;
    if (!tiltImu.isConnected()) return;

    const float currentAngle = tiltImu.getTiltAngle();
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(10)) != pdTRUE) return;

    // Стан перевіряємо вже під м'ютексом: зупинка/homing могли відбутися між перевіркою і захопленням
    if (holdActive && (state == TILT_STATE_IDLE || state == TILT_STATE_HOLDING)) {
        const float error = holdTargetDeg - currentAngle;
        if (fabs(error) > cfg.holdDeadband) {
            // Коригуємо позицію крокового двигуна відповідно до похибки гіроскопа
            const float correctionSpeed = constrain(fabs(error) * cfg.holdKp + 0.5f, 0.5f, cfg.maxSpeed);
            stepper.setMaxSpeed(correctionSpeed * currentStepsPerDegree);

            const long stepCorr = degToSteps(error * 0.4f);
            if (stepCorr != 0) {
                // Коригування не виходить за межі нахилу
                const long minSteps = degToSteps(cfg.minAngle);
                const long maxSteps = degToSteps(cfg.maxAngle);
                const long current = stepper.currentPosition();
                const long target = constrain(current + stepCorr, minSteps, maxSteps);
                // Кінцевик: не рухаємо назад у його бік, якщо він уже натиснутий
                const bool towardEndstop = (cfg.homingDirection < 0) ? (target < current) : (target > current);
                if (isEndstopPressed() && towardEndstop) {
                    holdActive = false;
                    stepper.stop();
                    setState(TILT_STATE_STOPPED, "Утримання зупинено: кінцевик крайньої точки");
                } else if (target != current) {
                    stepper.moveTo(target);
                    setState(TILT_STATE_HOLDING);
                }
            }
        }
    }
    xSemaphoreGive(mutex);
}

TiltStatus TiltController::getStatus() {
    TiltStatus st;
    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(50)) == pdTRUE) {
        st.state = static_cast<int>(state);
        st.stateStr = tiltStateToString(state);
        st.motorAngle = currentAngleDeg;
        st.targetAngle = targetAngleDeg;
        st.currentSpeed = (currentStepsPerDegree > 0.0f) ? (fabs(stepper.speed()) / currentStepsPerDegree) : 0.0f;
        st.isHomed = isHomed;
        st.endstopTriggered = isEndstopPressed();
        st.holdActive = holdActive;
        strncpy(st.errorMessage, lastError, sizeof(st.errorMessage) - 1);
        xSemaphoreGive(mutex);
    } else {
        st.stateStr = "BUSY";
    }

    st.gyroConnected = tiltImu.isConnected();
    st.gyroZeroConfigured = tiltImu.hasZeroOrientation();
    st.gyroAngle = tiltImu.getTiltAngle();
    st.pitchDeg = tiltImu.getPitch();
    st.rollDeg = tiltImu.getRoll();
    return st;
}

TiltHardwareConfig TiltController::getConfig() const {
    return cfg;
}

bool TiltController::applyConfig(const TiltHardwareConfig& newCfg, bool& rebootRequired) {
    if (!isfinite(newCfg.homeTargetAngle)) {
        Serial.println("[Tilt Ctrl] Відхилено конфігурацію: стартовий кут після homing має бути скінченним числом.");
        return false;
    }

    // Піни, полярності та адреса IMU застосовуються лише при старті (begin())
    rebootRequired = (newCfg.pinStep != cfg.pinStep ||
                      newCfg.pinDir != cfg.pinDir ||
                      newCfg.pinEnable != cfg.pinEnable ||
                      newCfg.pinEndstop != cfg.pinEndstop ||
                      newCfg.pinSda != cfg.pinSda ||
                      newCfg.pinScl != cfg.pinScl ||
                      newCfg.mpuAddress != cfg.mpuAddress ||
                      newCfg.stepActiveLow != cfg.stepActiveLow ||
                      newCfg.dirPositiveHigh != cfg.dirPositiveHigh ||
                      newCfg.enableActiveHigh != cfg.enableActiveHigh);

    if (xSemaphoreTake(mutex, pdMS_TO_TICKS(200)) != pdTRUE) {
        Serial.println("[Tilt Ctrl] Не вдалося захопити м'ютекс для застосування конфігурації.");
        return false;
    }
    cfg = newCfg;
    if (!rebootRequired) {
        applyKinematics();
    }
    xSemaphoreGive(mutex);

    if (!rebootRequired) {
        tiltImu.setAxis(cfg.tiltAxis);
    }
    saveConfig(); // Запис у flash не під м'ютексом
    return true;
}
