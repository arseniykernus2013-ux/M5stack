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
    auto cfg = M5.config();
    StickCP2.begin(cfg);
    StickCP2.Display.setRotation(1);
    StickCP2.Display.setTextSize(2);
    StickCP2.Display.fillScreen(BLACK);
    StickCP2.Display.setCursor(10, 10);
    StickCP2.Display.println("Wi-Fi Setup...");

    // Настройка Wi-Fi через точку доступа PocketAI_Setup
    WiFiManager wm;
    if (!wm.autoConnect("PocketAI_Setup")) {
        StickCP2.Display.println("WiFi Failed!");
        delay(3000);
        ESP.restart();
    }

    StickCP2.Display.fillScreen(BLACK);
    StickCP2.Display.setCursor(10, 10);
    StickCP2.Display.println("Pocket AI Ready!");
    StickCP2.Display.setTextSize(1);
    StickCP2.Display.setCursor(10, 40);
    StickCP2.Display.println("Hold [M5] button to speak");

    rec_data = (int16_t*)heap_caps_malloc(record_size * sizeof(int16_t), MALLOC_CAP_8BIT);
    StickCP2.Mic.begin();
}

void sendAudioToServer(uint8_t* data, size_t len) {
    if (WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/octet-stream");
    http.setTimeout(15000); // Ждем ответ от нейросети до 15 сек

    int httpResponseCode = http.POST(data, len);

    StickCP2.Display.fillScreen(BLACK);
    StickCP2.Display.setCursor(5, 5);
    StickCP2.Display.setTextSize(1);

    if (httpResponseCode > 0) {
        String response = http.getString();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, response);
        
        if (!error && doc["answer"].is<const char*>()) {
            const char* answer = doc["answer"];
            StickCP2.Display.println(answer);
        } else {
            StickCP2.Display.println(response);
        }
    } else {
        StickCP2.Display.printf("Server Error: %d\nCheck Termux IP!", httpResponseCode);
    }
    http.end();
}

void loop() {
    StickCP2.update();

    // Удержание большой кнопки M5 начинает запись голоса
    if (StickCP2.BtnA.wasPressed()) {
        StickCP2.Display.fillScreen(RED);
        StickCP2.Display.setCursor(20, 50);
        StickCP2.Display.setTextSize(2);
        StickCP2.Display.println("Listening...");

        if (StickCP2.Mic.isEnabled()) {
            StickCP2.Mic.record(rec_data, record_size, record_samplerate);
            while (StickCP2.Mic.isRecording()) {
                delay(1);
                StickCP2.update();
                if (!StickCP2.BtnA.isPressed()) {
                    break;
                }
            }
        }

        StickCP2.Display.fillScreen(BLUE);
        StickCP2.Display.setCursor(20, 50);
        StickCP2.Display.println("Thinking...");

        sendAudioToServer((uint8_t*)rec_data, record_size * sizeof(int16_t));
    }
    delay(10);
}
