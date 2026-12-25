#pragma once
#include <stdint.h>
struct Junction {
    enum { GO, CAUTION, STOP, CROSS, READY };
    unsigned state = GO;
    uint32_t since = 0;
    bool pending = false, raw = false, key = false;
    uint32_t change = 0, walk = 5000;
    // Переводит положение потенциометра от 0 до 1023 в длительность перехода от 5000 до 10000
    // мс. Значения выше 1023 ограничивает, чтобы время не превысило 10 с.
    static uint32_t span(unsigned x) {
        return 5000u + (x > 1023 ? 1023 : x) * 5000u / 1023u;
    }
    // Bits: R,Y,G, pedestrian R,G, buzzer
    // Принимает время, кнопку и положение ручки. После 25 мс устойчивого нажатия запоминает
    // заявку, а длительность фиксирует при входе в CROSS. На выходе шесть бит: три огня машин,
    // два пешеходных и звук.
    unsigned update(uint32_t now, bool pressed, unsigned knob) {
        if (pressed != raw) {
            raw = pressed;
            change = now;
        }
        if (raw != key && uint32_t(now - change) >= 25) {
            key = raw;
            if (key && state != CROSS)
                pending = true;
        }
        const uint32_t period[] = {5000, 2000, 3000, walk, 1000};
        uint32_t dt = now - since;
        if (dt >= period[state]) {
            if (state == GO)
                state = CAUTION;
            else if (state == CAUTION)
                state = STOP;
            else if (state == STOP && pending) {
                // Берём положение ручки один раз, чтобы время уже начатого перехода не менялось
                // на ходу.
                state = CROSS;
                walk = span(knob);
                pending = false;
            } else if (state == STOP || state == CROSS)
                state = READY;
            else
                state = GO;
            since = now;
            dt = 0;
        }
        if (state == CROSS) {
            bool blink = (walk - dt <= 2000), green = !blink || ((dt / 250) % 2 == 0);
            // В каждом интервале по 500 мс зуммер включён первые 70 мс.
            bool sound = (dt % 500) < 70;
            return 1u | (green ? 16u : 0u) | (sound ? 32u : 0u);
        }
        return 8u | (state == GO ? 4u : state == CAUTION ? 2u : state == STOP ? 1u : 3u);
    }
};
