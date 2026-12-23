#pragma once
#include <Arduino.h>

// Зв'язок поворотного столу з платою нахилу по Wi-Fi (HTTP, JSON).
// IP плати нахилу зберігається в NVS; фонова задача опитує /api/status.
class PlatformLink {
public:
    PlatformLink();

    // Завантажує IP з NVS і запускає фонову задачу опитування
    void begin();

    String getIp();
    // Порожній рядок очищує IP. Повертає false, якщо адреса некоректна.
    bool setIp(const String& ip, String& error);
    bool isConfigured();
    // Плата відповідала успішно протягом останніх кількох секунд
    bool isConnected();
    // Останній кешований JSON /api/status (порожній, якщо ще не отримано)
    String getCachedStatus();

    // Пошук плати нахилу в мережі за mDNS-іменем tilt-platform.local.
    // Знайдена адреса перевіряється через /api/status і зберігається як IP.
    bool discover(String& foundIp, String& error);

    // Синхронні запити до плати нахилу (короткий таймаут).
    // Повертає false при помилці транспорту; code = HTTP-код (0 якщо немає відповіді).
    bool request(const char* method, const char* path, const String* body,
                 int& code, String& response);

private:
    SemaphoreHandle_t mutex;
    String ip;
    String cachedStatus;
    uint32_t lastOkMs;
    bool hasOk;
    uint32_t ipGeneration;
    uint32_t lastDiscoverMs;

    static void pollTaskEntry(void* arg);
    void pollLoop();
    void loadIp();
    void saveIp();
};

extern PlatformLink platformLink;
