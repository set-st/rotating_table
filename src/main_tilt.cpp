#include <Arduino.h>
#include "tilt_config.h"
#include "tilt_controller.h"
#include "tilt_imu.h"
#include "tilt_web.h"
#include "wifi_manager.h"

// Задача керування: контур утримання за гіроскопом і обробка запитів гіроскопа.
// Вона єдина, що виконує I2C-операції IMU. Wi-Fi і HTTP її не блокують.
static void tiltControlTask(void* parameter) {
    (void)parameter;
    for (;;) {
        tiltCtrl.update();
        vTaskDelay(pdMS_TO_TICKS(3));
    }
}

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println("\n==================================================");
    Serial.println("  ESP32 Платформа Нахилу: Прошивка Керування");
    Serial.println("==================================================");

    // 1. Ініціалізація контролера руху (драйвер з опторозв'язкою, кінцевик, FreeRTOS завдання)
    if (!tiltCtrl.begin()) {
        Serial.println("[Error] Помилка ініціалізації контролера руху нахилу!");
    }

    // 2. Ініціалізація гіроскопа GY-521 (MPU-6050)
    TiltHardwareConfig cfg = tiltCtrl.getConfig();
    if (!tiltImu.begin(cfg.pinSda, cfg.pinScl, cfg.mpuAddress, cfg.tiltAxis)) {
        Serial.println("[Warning] GY-521 (MPU6050) не виявлено! Перевірте підключення I2C.");
    }

    // 3. Задача керування: IMU-фільтр і контур утримання кожні ~3 мс
    if (xTaskCreatePinnedToCore(tiltControlTask, "TiltCtrlTask", 6144, nullptr, 5, nullptr, 1) != pdPASS) {
        Serial.println("[Error] Не вдалося створити задачу керування нахилом!");
    }

    // 4. Автоматичний пошук крайньої точки (Homing) при увімкненні, якщо налаштовано
    if (cfg.autoHomeOnBoot) {
        Serial.println("[Boot] Запуск автоматичного пошуку крайньої точки...");
        tiltCtrl.startHoming(true);
    }

    // 5. Wi-Fi і HTTP-сервер. Підключення до роутера може тривати до WIFI_CONNECT_TIMEOUT_MS,
    //    але це не блокує задачу керування.
    wifiMgr.begin();
    wifiMgr.setupWiFi();
    tiltWeb.begin();

    Serial.println("[System] Платформа нахилу готова до роботи.");
}

void loop() {
    tiltWeb.handleClient();
    wifiMgr.handle();
    delay(5);
}
