#include "platform_link.h"
#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ESPmDNS.h>

PlatformLink platformLink;

static const char* NVS_TILT_NAMESPACE = "table_tilt";
static const char* NVS_TILT_KEY_IP = "ip";

// Таймаути синхронних запитів: усе разом не більше ~1.3 с на команду
static const int32_t CONNECT_TIMEOUT_MS = 500;
static const uint16_t READ_TIMEOUT_MS = 800;
// Плата вважається на зв'язку, якщо успішний опит був не старіше цього
static const uint32_t CONNECTED_WINDOW_MS = 5000;
static const uint32_t POLL_INTERVAL_MS = 1000;

PlatformLink::PlatformLink()
    : mutex(nullptr), lastOkMs(0), hasOk(false), ipGeneration(0), lastDiscoverMs(0) {}

void PlatformLink::begin() {
    mutex = xSemaphoreCreateMutex();
    loadIp();
    xTaskCreatePinnedToCore(pollTaskEntry, "tilt_poll", 6144, this, 1, nullptr, 0);
    Serial.println("[PlatformLink] Фонове опитування плати нахилу запущено");
}

void PlatformLink::loadIp() {
    Preferences prefs;
    prefs.begin(NVS_TILT_NAMESPACE, true);
    String saved = prefs.getString(NVS_TILT_KEY_IP, "");
    prefs.end();
    xSemaphoreTake(mutex, portMAX_DELAY);
    ip = saved;
    xSemaphoreGive(mutex);
    if (saved.length() > 0) {
        Serial.printf("[PlatformLink] IP плати нахилу: %s\n", saved.c_str());
    }
}

void PlatformLink::saveIp() {
    Preferences prefs;
    prefs.begin(NVS_TILT_NAMESPACE, false);
    prefs.putString(NVS_TILT_KEY_IP, ip);
    prefs.end();
}

String PlatformLink::getIp() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    String copy = ip;
    xSemaphoreGive(mutex);
    return copy;
}

bool PlatformLink::isConfigured() {
    return getIp().length() > 0;
}

bool PlatformLink::setIp(const String& input, String& error) {
    String normalized = input;
    normalized.trim();
    if (normalized.length() > 0) {
        IPAddress addr;
        if (!addr.fromString(normalized)) {
            error = "Некоректна IP-адреса";
            return false;
        }
        normalized = addr.toString();
    }

    xSemaphoreTake(mutex, portMAX_DELAY);
    ip = normalized;
    ipGeneration++;          // відкидаємо результати опитування старого IP
    cachedStatus = "";
    hasOk = false;
    xSemaphoreGive(mutex);

    saveIp();
    Serial.printf("[PlatformLink] Збережено IP плати нахилу: '%s'\n", normalized.c_str());
    return true;
}

bool PlatformLink::isConnected() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    bool connected = hasOk && (millis() - lastOkMs) < CONNECTED_WINDOW_MS;
    xSemaphoreGive(mutex);
    return connected;
}

String PlatformLink::getCachedStatus() {
    xSemaphoreTake(mutex, portMAX_DELAY);
    String copy = cachedStatus;
    xSemaphoreGive(mutex);
    return copy;
}

bool PlatformLink::discover(String& foundIp, String& error) {
    IPAddress addr = MDNS.queryHost("tilt-platform", 2000);
    if (addr == IPAddress()) {
        error = "Плату нахилу не знайдено в мережі; введіть IP вручну";
        return false;
    }
    const String candidate = addr.toString();

    // Перевіряємо, що відповідає саме плата нахилу (у її /api/status є поле wifi_mode)
    HTTPClient http;
    http.setReuse(false);
    http.setConnectTimeout(CONNECT_TIMEOUT_MS);
    http.setTimeout(READ_TIMEOUT_MS);
    bool isTilt = false;
    if (http.begin("http://" + candidate + "/api/status")) {
        const int code = http.GET();
        if (code == 200) {
            isTilt = http.getString().indexOf("wifi_mode") >= 0;
        }
        http.end();
    }
    if (!isTilt) {
        error = "Знайдено пристрій " + candidate + ", але це не плата нахилу";
        return false;
    }

    if (!setIp(candidate, error)) {
        return false;
    }
    foundIp = candidate;
    return true;
}

bool PlatformLink::request(const char* method, const char* path, const String* body,
                           int& code, String& response) {
    code = 0;
    response = "";
    String target = getIp();
    if (target.length() == 0) {
        return false;
    }

    HTTPClient http;
    http.setReuse(false);
    http.setConnectTimeout(CONNECT_TIMEOUT_MS);
    http.setTimeout(READ_TIMEOUT_MS);
    if (!http.begin("http://" + target + path)) {
        return false;
    }

    if (body) {
        http.addHeader("Content-Type", "application/json");
    }
    if (strcmp(method, "POST") == 0) {
        code = http.POST(body ? *body : String(""));
    } else {
        code = http.GET();
    }
    if (code > 0) {
        response = http.getString();
    }
    http.end();
    return code > 0;
}

void PlatformLink::pollTaskEntry(void* arg) {
    static_cast<PlatformLink*>(arg)->pollLoop();
}

void PlatformLink::pollLoop() {
    for (;;) {
        String target;
        uint32_t generation;
        xSemaphoreTake(mutex, portMAX_DELAY);
        target = ip;
        generation = ipGeneration;
        xSemaphoreGive(mutex);

        // Автопошук: IP не задано або плата не відповідає — пробуємо знайти її по mDNS (раз на 30 с)
        const uint32_t now = millis();
        if ((target.length() == 0 || !isConnected()) && now - lastDiscoverMs >= 30000) {
            lastDiscoverMs = now;
            String found, err;
            if (discover(found, err)) {
                Serial.printf("[PlatformLink] Плату нахилу знайдено автоматично: %s\n", found.c_str());
                vTaskDelay(pdMS_TO_TICKS(POLL_INTERVAL_MS));
                continue;
            }
        }

        if (target.length() > 0) {
            int code = 0;
            String response;
            bool ok = request("GET", "/api/status", nullptr, code, response);
            if (ok && code == 200) {
                JsonDocument doc;
                // Кешуємо лише JSON-об'єкт; парсинг виконується без м'ютекса
                if (!deserializeJson(doc, response) && doc.is<JsonObject>()) {
                    xSemaphoreTake(mutex, portMAX_DELAY);
                    if (generation == ipGeneration) {
                        cachedStatus = response;
                        lastOkMs = millis();
                        hasOk = true;
                    }
                    xSemaphoreGive(mutex);
                }
            }
        }
        vTaskDelay(pdMS_TO_TICKS(POLL_INTERVAL_MS));
    }
}
