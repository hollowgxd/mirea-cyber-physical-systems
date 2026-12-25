// STM32 Nucleo-C031C6, Arduino/STM32duino. Светофор для учебной модели.
#include <Arduino.h>
#include "logic.h"
Junction light;
const uint8_t ledPin[] = {2, 3, 4, 5, 6};
const uint8_t buttonPin = 7, buzzerPin = 8;
// Настраивает 10-разрядный АЦП, подтяжку входа D7 и выходы D2–D6, D8. Потенциометр читается с
// A0.
void setup() {
    analogReadResolution(10);
    pinMode(buttonPin, INPUT_PULLUP);
    for (unsigned i = 0; i < 5; i++)
        pinMode(ledPin[i], OUTPUT);
    pinMode(buzzerPin, OUTPUT);
}

// Инвертирует уровень кнопки, потому что нажатие даёт ноль. Передаёт входы автомату и
// записывает новые уровни при изменении маски. Бит 5 включает или выключает тон 1600 Гц.
void loop() {
    static unsigned old = 255;
    unsigned v = light.update(millis(), !digitalRead(buttonPin), analogRead(A0));
    if (v != old) {
        for (unsigned i = 0; i < 5; i++)
            digitalWrite(ledPin[i], (v >> i) & 1);
        if ((old ^ v) & 32) {
            if (v & 32)
                tone(buzzerPin, 1600);
            else
                noTone(buzzerPin);
        }
        old = v;
    }
}
