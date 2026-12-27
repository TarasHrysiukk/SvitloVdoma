# 💡 SvitloVdoma — Моніторинг світла та інтернету на ESP8266

Проєкт на **ESP8266**, який у реальному часі повідомляє в Telegram про появу/зникнення світла та відрізняє блекаут від збою інтернету.

## ⚙️ Як це працює
Плата працює у звичайній розетці (без ДБЖ):
- ⚡ **Світло з'явилося:** при старті ESP8266 напряму пише в Telegram усім зі списку (повторює, доки кожен не отримає).
- 🔌 **Світло зникло:** плата кожні 15 сек пінгує **Healthchecks.io**. Коли пінги припиняються — сервіс шле алерт у Telegram.
- 🌐 **Збій інтернету:** після 9 невдалих пінгів поспіль (~2 хв 15 сек) і відновлення зв'язку плата окремо сповіщає, що світло було, а зникав лише інтернет.

## 🛠️ Що потрібно
- Плата **ESP8266** (NodeMCU / Wemos D1 Mini) + зарядка 5V з USB-кабелем.
- Telegram-бот (через [@BotFather](https://t.me/BotFather)) і Chat ID отримувачів (через [@userinfobot](https://t.me/userinfobot)). *Кожен має натиснути `/start` у боті.*
- Акаунт на [Healthchecks.io](https://healthchecks.io/).

## 🚀 Швидкий старт
1. Відкрий `.ino` в **Arduino IDE** (має бути встановлена підтримка плат **ESP8266**).
2. Заповни свої дані у верхній частині коду та проший плату:

```cpp
const char* ssid = "WIFI NAME";
const char* password = "WIFI PASS";
const char* botToken = "Telegram bot token";
const char* healthchecksUrl = "[https://hc-ping.com/YOU_LINK](https://hc-ping.com/YOU_LINK)";

Recipient recipients[] = {
  {"ID", false}, // Отримувач 1
  {"ID2", false}  // Отримувач 2
};
const uint8_t recipientsCount = 2;
```

## 🔔 Налаштування Healthchecks.io (Webhook)
1. Створи check на [healthchecks.io](https://healthchecks.io/) та скопіюй його ping URL у код.
2. Зайди в **Integrations** → **Webhook** → **Add Integration**:
   - **Method:** `POST`
   - **URL:** `https://api.telegram.org/bot<YOUR_BOT_TOKEN>/sendMessage`
   - **Headers:** `Content-Type: application/json`
   - **Body:**

```json
{
  "chat_id": "<YOUR_TELEGRAM_ID>",
  "text": "🔴🔌 Повелитель світла вирішив, що з вас досить, і смикнув рубильник назад! Ласкаво просимо в темне царство"
}
```

3. Для другого отримувача (дружини/друга) додай ще один такий самий Webhook, змінивши лише `chat_id`.