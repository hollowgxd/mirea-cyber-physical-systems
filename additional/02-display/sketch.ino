// Поверх шаблона ST Nucleo - SPI Display (DC=D2, CS=D3).
#include <Arduino.h>
#include <SPI.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ILI9341.h>
#include "logic.h"
Adafruit_ILI9341 tft(3, 2);
Panel panel;
// Готовит вход кнопки D4 и АЦП, запускает дисплей и выбирает ориентацию 320 × 240. Перенос
// строк отключён: надпись должна помещаться в рамку целиком.
void setup() {
    analogReadResolution(10);
    pinMode(4, INPUT_PULLUP);
    tft.begin();
    tft.setRotation(1);
    tft.setTextWrap(false);
    tft.fillScreen(ILI9341_BLACK);
}

// Считывает A3 для X и A0 для Y. Кнопка замыкается на землю, поэтому её уровень инвертирован.
// Решение о перерисовке принимает frame.
void loop() {
    frame(tft, panel, millis(), analogRead(A3), analogRead(A0), !digitalRead(4));
}
