#include <stdio.h>
#include <assert.h>
#include <math.h>
#include "logic.c"
// Моделирует 401 измерение с шагом 10 мс и шумом до 60 кодов в обе стороны. На шаге 180 задание
// меняется с 1600 на 2450. В конце числа 0…16 проверяют, что самый старый отсчёт удалён из
// окна.
int main(void) {
    Filter s = {0};
    float plant = 420;
    uint32_t x = 17;
    puts("t_ms,raw,mean16,ema,duty,reference");
    for (int i = 0; i <= 400; i++) {
        x = x * 1664525u + 1013904223u;
        int noise = (int)((x >> 16) % 121) - 60;
        int ref = i < 180 ? 1600 : 2450;
        int raw = (int)plant + noise;
        if (raw < 0)
            raw = 0;
        if (raw > 4095)
            raw = 4095;
        sample(&s, (uint16_t)raw, ref);
        assert(s.duty >= 0 && s.duty <= 1 && s.used <= 16);
        if (i == 0)
            assert(s.ema == raw && s.mean == raw);
        if (i == 179 || i == 400)
            assert(fabs(s.ema - ref) < 60);
        printf("%d,%d,%.2f,%.2f,%.6f,%d\n", 10 * i, raw, s.mean, s.ema, s.duty, ref);
        plant += 0.18f * (420 + 3000 * s.duty - plant);
    }
    Filter u = {0};
    for (unsigned i = 0; i <= 16; i++)
        sample(&u, i, 0);
    assert(u.mean == 8.5f && u.duty == 0);
    fprintf(stderr, "OK: 401 samples, 2 setpoints, saturation and window test\n");
}
