#include "ota_updater.h"

#include <ArduinoJson.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>

OtaUpdater otaUpdater;

bool OtaUpdater::findFirmwareAsset(const String& releaseJson,
                                   const String& expectedAssetName,
                                   OtaReleaseInfo& info) {
    JsonDocument doc;
    if (deserializeJson(doc, releaseJson)) {
        info.error = "Некоректна відповідь GitHub API";
        return false;
    }

    info.tagName = doc["tag_name"] | "";
    JsonArray assets = doc["assets"].as<JsonArray>();
    for (JsonObject asset : assets) {
        const String name = asset["name"] | "";
        if (name != expectedAssetName) {
            continue;
        }
        info.downloadUrl = asset["browser_download_url"] | "";
        info.assetName = name;
        info.assetSize = asset["size"] | 0;
        if (info.downloadUrl.length() > 0 && info.assetSize > 0) {
            return true;
        }
    }

    info.error = "У релізі GitHub не знайдено файл " + expectedAssetName;
    return false;
}

OtaReleaseInfo OtaUpdater::getLatestRelease(const String& assetName) {
    OtaReleaseInfo info = {};
    if (WiFi.status() != WL_CONNECTED) {
        info.error = "OTA потребує підключення ESP32 до роутера з доступом до Інтернету; режим SoftAP не підходить";
        return info;
    }
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(15);
    HTTPClient http;
    http.setTimeout(20000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, GITHUB_API_URL)) {
        info.error = "Не вдалося підключитися до GitHub";
        return info;
    }
    http.addHeader("User-Agent", "rotating-table-esp32");
    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        info.error = "Помилка підключення до GitHub: " + String(code) +
                     " (" + HTTPClient::errorToString(code) + ")";
        http.end();
        return info;
    }

    String body = http.getString();
    http.end();
    if (findFirmwareAsset(body, assetName, info)) {
        info.available = true;
    }
    return info;
}

bool OtaUpdater::installLatestRelease(String& error, const String& assetName) {
    OtaReleaseInfo release = getLatestRelease(assetName);
    if (!release.available) {
        error = release.error;
        return false;
    }

    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(15);
    HTTPClient http;
    http.setTimeout(30000);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    if (!http.begin(client, release.downloadUrl)) {
        error = "Не вдалося відкрити BIN-файл релізу";
        return false;
    }
    http.addHeader("User-Agent", "rotating-table-esp32");
    const int code = http.GET();
    if (code != HTTP_CODE_OK) {
        error = "Помилка завантаження прошивки: " + String(code) +
                " (" + HTTPClient::errorToString(code) + ")";
        http.end();
        return false;
    }

    const int contentLength = http.getSize();
    if (contentLength <= 0 || (release.assetSize > 0 &&
                               static_cast<size_t>(contentLength) != release.assetSize)) {
        error = "Некоректний розмір BIN-файла";
        http.end();
        return false;
    }
    if (!Update.begin(static_cast<size_t>(contentLength))) {
        const esp_partition_t* nextPartition = esp_ota_get_next_update_partition(nullptr);
        if (nextPartition && static_cast<size_t>(contentLength) > nextPartition->size) {
            error = "Прошивка (" + String(contentLength) + " байт) більша за доступний "
                    "OTA-розділ (" + String(nextPartition->size) +
                    " байт). Для переходу з v1.0.6 потрібне одноразове прошивання "
                    "основної плати через USB з новою таблицею розділів.";
        } else {
            error = "Не вдалося розпочати OTA-оновлення: " +
                    String(Update.errorString());
        }
        http.end();
        return false;
    }

    WiFiClient* stream = http.getStreamPtr();
    const size_t expected = static_cast<size_t>(contentLength);
    const size_t written = Update.writeStream(*stream);
    String detail;
    bool success = false;
    if (written != expected) {
        detail = "записано " + String(written) + " з " + String(expected) + " байт, з'єднання перервалося";
    } else if (!Update.end()) {
        detail = "Update.end: " + String(Update.errorString());
    } else if (!Update.isFinished()) {
        detail = "запис не завершено";
    } else {
        success = true;
    }
    http.end();
    if (!success) {
        // Код помилки читаємо ДО abort(): після нього getError() завжди повертає ABORT
        const uint8_t code = Update.getError();
        Update.abort();
        error = "Помилка запису прошивки: " + detail + " (код " + String(code) + ")";
        Serial.printf("[OTA] %s\n", error.c_str());
        return false;
    }
    return true;
}
