#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>

// Налаштування підключення до Wi-Fi
const char* ssid = "YOUR_WIFI_SSID";
const char* password = "YOUR_WIFI_PASSWORD";

// Посилання на розгорнутий Google Apps Script (має закінчуватися на /exec)
const char* scriptUrl = "https://script.google.com/macros/s/YOUR_SCRIPT_ID/exec";

// Посилання для пінгу Healthchecks.io
const char* healthchecksUrl = "https://hc-ping.com/YOUR_HEALTHCHECKS_UUID";

// Лічильник невдалих пінгів та прапорець
uint8_t failedPingsCount = 0;
const uint8_t maxFailedPingsBeforeAlert = 9; // 9 * 15 сек = ~2 хв 15 сек
bool internetDownAlertSent = false;

// Функція відправки події в Google Apps Script
bool sendEventToScript(const char* eventName) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("Script: немає Wi-Fi"));
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();
  client.setTimeout(10000);

  HTTPClient http;
  http.setTimeout(10000);
  // Google Apps Script робить редірект (302), тому обов'язково дозволяємо слідувати за ним
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);

  String url = String(scriptUrl) + "?event=" + eventName;

  if (!http.begin(client, url)) {
    Serial.println(F("Script: http.begin не стартував"));
    return false;
  }

  int httpCode = http.GET();
  http.end();
  client.stop();

  if (httpCode == 200 || httpCode == 302) {
    Serial.printf("Подію '%s' успішно передано у скрипт (код: %d)\n", eventName, httpCode);
    return true;
  }

  Serial.printf("Помилка відправки '%s': код %d\n", eventName, httpCode);
  return false;
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.printf("\nПідключаємося до Wi-Fi: %s\n", ssid);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);

  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  Serial.println(F("\nWi-Fi успішно підключено!"));

  // Повідомляємо скрипт про ввімкнення світла (повторюємо, поки не дійде)
  while (!sendEventToScript("power_on")) {
    Serial.println(F("Подію 'power_on' не доставлено, повторимо за 3 сек..."));
    delay(3000);
  }

  Serial.println(F("Переходимо до моніторингу..."));
}

void loop() {
  if (WiFi.status() == WL_CONNECTED) {
    WiFiClientSecure client;
    client.setInsecure();
    client.setTimeout(5000);

    HTTPClient http;
    http.setTimeout(5000);

    int httpCode = -1;
    if (http.begin(client, healthchecksUrl)) {
      httpCode = http.GET();
      http.end();
    }

    if (httpCode == 200) {
      if (failedPingsCount >= maxFailedPingsBeforeAlert && !internetDownAlertSent) {
        if (sendEventToScript("internet_back")) {
          internetDownAlertSent = true;
          failedPingsCount = 0;
          Serial.println(F("Зв'язок відновився, скрипт повідомлено!"));
        } else {
          Serial.println(F("Зв'язок є, але скрипт ще не відповів. Повторимо за 15 сек..."));
        }
      } else {
        failedPingsCount = 0;
        internetDownAlertSent = false;
        Serial.println(F("Healthcheck успішний (200)."));
      }
    } else {
      failedPingsCount++;
      Serial.printf("Збій пінгу Healthcheck: %d/%d (код: %d)\n", failedPingsCount, maxFailedPingsBeforeAlert, httpCode);

      if (failedPingsCount >= maxFailedPingsBeforeAlert && !internetDownAlertSent) {
        if (sendEventToScript("internet_back")) {
          internetDownAlertSent = true;
          Serial.println(F("Пуш про збій інтернету передано у скрипт!"));
        }
      }
    }
  } else {
    failedPingsCount++;
    Serial.printf("Wi-Fi втрачено (%d/%d). Чекаємо перепідключення...\n", failedPingsCount, maxFailedPingsBeforeAlert);
  }

  delay(15000);
}