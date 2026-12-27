#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecure.h>

// Дані для підключення до Wi-Fi
const char* ssid = "WIFI NAME"; //!!!!!!!!!!!!!!!
const char* password = "WIFI PASS"; //!!!!!!!!!!!!!!!

// Дані бота та посилання
const char* botToken = "Telegram bot token"; //!!!!!!!!!!!!!!!
const char* healthchecksUrl = "https://hc-ping.com/YOU_LINK"; //!!!!!!!!!!!!!!!

// Структура для одержувачів
struct Recipient {
  const char* chatId;
  bool delivered;
};

Recipient recipients[] = {
  {"ID", false}, // YOUR TELEGRAM ID !!!!!!!!!!!!!!!
  {"ID", false}  // YOUR FRIEND TELEGRAM ID !!!!!!!!!!!!!!!
};
const uint8_t recipientsCount = 2;

// Тексти повідомлень
const char* powerOnMessage = "🟢⚡️ Повелитель світла змилувався й смикнув рубильник! Всім терміново ставити павербанки на зарядку!";
const char* alertMessage = "🟢⚠️ Хвилинка конспірології скасовується: Повелитель світла спить спокійно. Зникав лише інтернет, а розетки працювали весь час!";

// Лічильник невдалих пінгів та прапорець
uint8_t failedPingsCount = 0;
const uint8_t maxFailedPingsBeforeAlert = 9; // 9 * 15 сек = ~2 хв 15 сек
bool internetDownAlertSent = false;

// Функція відправки через захищене з'єднання HTTPS (Telegram)
bool sendTelegramMessage(const char* chatId, const char* messageText) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println(F("TG: немає Wi-Fi"));
    return false;
  }

  WiFiClientSecure client;
  client.setInsecure();
  client.setBufferSizes(1024, 512);
  client.setTimeout(7000);

  HTTPClient http;
  http.setTimeout(7000);
  http.setReuse(false);

  String url;
  url.reserve(96);
  url = F("https://api.telegram.org/bot");
  url += botToken;
  url += F("/sendMessage");

  if (!http.begin(client, url)) {
    Serial.printf("TG: http.begin не стартував | heap: %u\n", ESP.getFreeHeap());
    return false;
  }

  http.addHeader(F("Content-Type"), F("application/json"));

  String payload;
  payload.reserve(64 + strlen(chatId) + strlen(messageText));
  payload = F("{\"chat_id\":\"");
  payload += chatId;
  payload += F("\",\"text\":\"");
  payload += messageText;
  payload += F("\"}");

  int httpCode = http.POST(payload);
  String errStr = http.errorToString(httpCode);
  http.end();
  client.stop();

  if (httpCode == 200) {
    return true;
  }

  Serial.printf("TG помилка: %d (%s) | heap: %u\n", httpCode, errStr.c_str(), ESP.getFreeHeap());
  return false;
}
// Допоміжна функція: пробує доставити повідомлення всім, кому ще не дійшло
bool deliverToAll(const char* messageText) {
  bool allDelivered = true;

  for (uint8_t i = 0; i < recipientsCount; i++) {
    if (!recipients[i].delivered) {
      if (sendTelegramMessage(recipients[i].chatId, messageText)) {
        recipients[i].delivered = true;
        Serial.printf("Пуш успішно доставлено в чат %s!\n", recipients[i].chatId);
      } else {
        allDelivered = false;
      }
    }
  }

  return allDelivered;
}

void resetRecipientsDelivery() {
  for (uint8_t i = 0; i < recipientsCount; i++) {
    recipients[i].delivered = false;
  }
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

  // Стартовий пуш: повторюємо, поки не отримаємо 200 для всіх одержувачів
  while (!deliverToAll(powerOnMessage)) {
    Serial.println(F("Стартовий пуш ще не доставлено, повторимо за 3 сек..."));
    delay(3000);
  }

  Serial.println(F("Усі стартові пуші доставлені! Переходимо до моніторингу..."));
  resetRecipientsDelivery();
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
      // Якщо був зафіксований збій, але сповіщення ще не було доставлене — дотискаємо його
      if (failedPingsCount >= maxFailedPingsBeforeAlert && !internetDownAlertSent) {
        if (deliverToAll(alertMessage)) {
          internetDownAlertSent = true;
          failedPingsCount = 0;
          resetRecipientsDelivery();
          Serial.println(F("Зв'язок відновився, пуш про інтернет успішно доставлено!"));
        } else {
          Serial.println(F("Зв'язок з'явився, але пуш у Telegram ще не пройшов. Повторимо за 15 сек..."));
        }
      } else {
        failedPingsCount = 0;
        internetDownAlertSent = false;
        resetRecipientsDelivery();
        Serial.println(F("Healthcheck успішний (200)."));
      }
    } else {
      failedPingsCount++;
      Serial.printf("Збій пінгу Healthcheck: %d/%d (код: %d)\n", failedPingsCount, maxFailedPingsBeforeAlert, httpCode);

      // Після досягнення порогу — щоциклу пробуємо слати, поки не отримаємо 200 для всіх
      if (failedPingsCount >= maxFailedPingsBeforeAlert && !internetDownAlertSent) {
        Serial.println(F("Поріг збоїв досягнуто. Пробуємо надіслати пуш у Telegram..."));
        if (deliverToAll(alertMessage)) {
          internetDownAlertSent = true;
          resetRecipientsDelivery();
          Serial.println(F("Пуш про збій інтернету успішно доставлено!"));
        } else {
          Serial.println(F("Пуш не доставлено (немає інтернету). Повторимо за 15 сек..."));
        }
      }
    }
  } else {
    failedPingsCount++;
    Serial.printf("Wi-Fi втрачено (%d/%d). Чекаємо перепідключення...\n", failedPingsCount, maxFailedPingsBeforeAlert);
  }

  delay(15000);
}