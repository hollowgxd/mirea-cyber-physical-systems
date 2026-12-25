#include <WiFi.h>
#include <PubSubClient.h>
#include "logic.h"

// Для частного шлюза Wokwi: адрес ПК внутри симулятора.
// При другой схеме укажите доступный тестовый брокер и тот же префикс на ПК.
const char *HOST = "host.wokwi.internal";
const char *PREFIX = "cv/";
const int RED_LED = 2, GREEN_LED = 4;
WiFiClient tcp;
PubSubClient mqtt(tcp);
State leds;
uint32_t attempt = 0, received = 0;
// Переносит два логических флага на GPIO2 и GPIO4 ESP32. Уровень HIGH соответствует включённому
// светодиоду в данной схеме.
void displayState() {
    digitalWrite(RED_LED, leds.red ? HIGH : LOW);
    digitalWrite(GREEN_LED, leds.green ? HIGH : LOW);
}

// Отбрасывает чужой префикс, печатает доли в последовательный порт и передаёт команды в setLED.
// Время последнего приёма обновляют и измерения, и корректные команды.
void onMessage(char *topic, byte *bytes, unsigned n) {
    if (strncmp(topic, PREFIX, strlen(PREFIX)) != 0)
        return;
    const char *name = topic + strlen(PREFIX);
    if (!strcmp(name, "red_ratio") || !strcmp(name, "green_ratio")) {
        Serial.print(name);
        Serial.print("=");
        Serial.write(bytes, n);
        Serial.println();
        received = millis();
    } else if (setLED(leds, name, bytes, n)) {
        received = millis();
        displayState();
    }
}

// Один раз задаёт режимы выводов, открывает Serial на 115200 бод и начинает подключение к
// Wi-Fi. Задаёт адрес брокера и функцию, которую MQTT вызовет при получении сообщения.
void setup() {
    pinMode(RED_LED, OUTPUT);
    pinMode(GREEN_LED, OUTPUT);
    displayState();
    Serial.begin(115200);
    WiFi.begin("Wokwi-GUEST", "", 6);
    mqtt.setServer(HOST, 1883);
    mqtt.setCallback(onMessage);
}

// Обслуживает MQTT или повторяет подключение не чаще раза в две секунды. После семи секунд без
// данных гасит огни. Подписка cv/+ принимает один уровень тем под cv/.
void loop() {
    if (!mqtt.connected()) {
        if (WiFi.status() == WL_CONNECTED && millis() - attempt >= 2000) {
            attempt = millis();
            String id = String("vision-") + String((uint32_t)ESP.getEfuseMac(), HEX);
            if (mqtt.connect(id.c_str())) {
                String topic = String(PREFIX) + "+";
                mqtt.subscribe(topic.c_str(), 1);
            }
        }
    } else
        mqtt.loop();
    // При потере связи не оставляем последнее состояние включённым навсегда.
    if (millis() - received > 7000 && (leds.red || leds.green)) {
        leds.red = false;
        leds.green = false;
        displayState();
    }
    delay(5);
}
