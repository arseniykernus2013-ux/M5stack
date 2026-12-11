#include <M5StickCPlus2.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// Актуальный IP-адрес и порт твоего сервера в Termux
const char* serverUrl = "http://192.168.0.5:5000/ask";

static constexpr const size_t record_number = 256;
static constexpr const size_t record_length = 240;
static constexpr const size_t record_size = record_number * record_length;
static constexpr const size_t record_samplerate = 16000;
static int16_t *rec_data;

void setup() {
    auto cfg = StickCP2.config();
    StickCP2.begin(cfg);
    StickCP2.Display.setRotation(1);
    StickCP2.Display.setTextSize(2);
    StickCP2.Display.fillScreen(BLACK);
    StickCP2.Display.setCursor(10, 10);
    StickCP2.Display.println("Wi-Fi Setup...");

    // Настройка Wi-Fi через точку доступа
    WiFiManager wm;
    if (!wm.autoConnect("PocketAI_Setup")) {
        StickCP2.Display.println("WiFi Failed!");
        delay(3000);
        ESP.restart();
    }

    StickCP2.Display.fillScreen(BLACK);
    StickCP2.Display.setCursor(10, 10);
    StickCP2.Display.println("PocketAI Ready!");
    StickCP2.Display.println("Hold M5 to talk");

    // Выделение памяти под запись звука
    rec_data = (int16_t*)heap_caps_malloc(record_size * sizeof(int16_t), MALLOC_CAP_8BIT);
    memset(rec_data, 0, record_size * sizeof(int16_t));
    
    // Включаем встроенный микрофон
    StickCP2.Mic.begin();
}

void loop() {
    StickCP2.update();

    // Если зажата большая кнопка M5 (BtnA)
    if (StickCP2.BtnA.wasPressed()) {
        StickCP2.Display.fillScreen(BLACK);
        StickCP2.Display.setCursor(10, 10);
        StickCP2.Display.setTextColor(RED);
        StickCP2.Display.println("Listening...");
        StickCP2.Display.setTextColor(WHITE);

        // Запись аудио с микрофона
        size_t recorded = 0;
        while (StickCP2.BtnA.isPressed() && recorded < record_size) {
            StickCP2.update();
            size_t to_read = (record_size - recorded >= record_length) ? record_length : (record_size - recorded);
            if (StickCP2.Mic.record(&rec_data[recorded], to_read, record_samplerate)) {
                recorded += to_read;
            }
        }

        StickCP2.Display.fillScreen(BLACK);
        StickCP2.Display.setCursor(10, 10);
        StickCP2.Display.println("Thinking...");

        // Отправка аудио на сервер
        if (WiFi.status() == WL_CONNECTED && recorded > 0) {
            HTTPClient http;
            http.begin(serverUrl);
            http.addHeader("Content-Type", "application/octet-stream");
            http.setTimeout(15000);

            int httpResponseCode = http.POST((uint8_t*)rec_data, recorded * sizeof(int16_t));

            StickCP2.Display.fillScreen(BLACK);
            StickCP2.Display.setCursor(10, 10);

            if (httpResponseCode > 0) {
                String response = http.getString();
                JsonDocument doc;
                DeserializationError error = deserializeJson(doc, response);

                if (!error && doc["answer"].is<const char*>()) {
                    StickCP2.Display.println(doc["answer"].as<const char*>());
                } else {
                    StickCP2.Display.println(response);
                }
            } else {
                StickCP2.Display.print("Err: ");
                StickCP2.Display.println(httpResponseCode);
            }
            http.end();
        }
    }
    delay(10);
}
