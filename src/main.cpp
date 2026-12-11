#include <M5Unified.h>
#include <WiFi.h>
#include <WiFiManager.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>

// Укажи актуальный IP-адрес и порт твоего сервера в Termux
const char* serverUrl = "http://192.168.0.5:5000/ask";

static constexpr const size_t record_number = 256;
static constexpr const size_t record_length = 240;
static constexpr const size_t record_size = record_number * record_length;
static constexpr const size_t record_samplerate = 16000;
static int16_t *rec_data;

void setup() {
    auto cfg = M5.config();
    M5.begin(cfg);
    M5.Display.setRotation(1);
    M5.Display.setTextSize(2);
    M5.Display.fillScreen(BLACK);
    M5.Display.setCursor(10, 10);
    M5.Display.println("Wi-Fi Setup...");

    // Настройка Wi-Fi через точку доступа PocketAI_Setup
    WiFiManager wm;
    if (!wm.autoConnect("PocketAI_Setup")) {
        M5.Display.println("WiFi Failed!");
        delay(3000);
        ESP.restart();
    }

    M5.Display.fillScreen(BLACK);
    M5.Display.setCursor(10, 10);
    M5.Display.println("Pocket AI Ready!");
    M5.Display.setTextSize(1);
    M5.Display.setCursor(10, 40);
    M5.Display.println("Hold [M5] button to speak");

    rec_data = (int16_t*)heap_caps_malloc(record_size * sizeof(int16_t), MALLOC_CAP_8BIT);
    M5.Mic.begin();
}

void sendAudioToServer(uint8_t* data, size_t len) {
    if (WiFi.status() != WL_CONNECTED) return;

    HTTPClient http;
    http.begin(serverUrl);
    http.addHeader("Content-Type", "application/octet-stream");
    http.setTimeout(15000); // Ждем ответ от нейросети до 15 сек

    int httpResponseCode = http.POST(data, len);

    M5.Display.fillScreen(BLACK);
    M5.Display.setCursor(5, 5);
    M5.Display.setTextSize(1);

    if (httpResponseCode > 0) {
        String response = http.getString();
        JsonDocument doc;
        DeserializationError error = deserializeJson(doc, response);
        
        if (!error && doc["answer"].is<const char*>()) {
            const char* answer = doc["answer"];
            M5.Display.println(answer);
        } else {
            M5.Display.println(response);
        }
    } else {
        M5.Display.printf("Server Error: %d\nCheck Termux IP!", httpResponseCode);
    }
    http.end();
}

void loop() {
    M5.update();

    // Нажатие большой кнопки M5 начинает запись
    if (M5.BtnA.wasPressed()) {
        M5.Display.fillScreen(RED);
        M5.Display.setCursor(20, 50);
        M5.Display.setTextSize(2);
        M5.Display.println("Listening...");

        if (M5.Mic.isEnabled()) {
            M5.Mic.record(rec_data, record_size, record_samplerate);
            while (M5.Mic.isRecording()) {
                delay(1);
                M5.update();
                if (M5.BtnA.wasReleased()) break;
            }
        }

        M5.Display.fillScreen(BLUE);
        M5.Display.setCursor(20, 50);
        M5.Display.println("Thinking...");

        sendAudioToServer((uint8_t*)rec_data, record_size * sizeof(int16_t));
    }
    delay(10);
}
