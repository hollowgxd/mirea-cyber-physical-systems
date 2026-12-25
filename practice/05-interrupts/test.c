#include <stdio.h>
#include <assert.h>
#include "logic.c"
// Имитирует дребезг и три нажатия длительностью 150, 800 и 799 мс. Сравнение последних двух
// проверяет, с какой стороны границы 800 мс переключается второй индикатор.
int main(void) {
    Button s = {0};
    unsigned raw = 0, stable = 0;
    puts("t_ms,pressed,led,led2,pwm_pct,actions");
    for (unsigned t = 0; t <= 2600; t++) {
        unsigned bit = (t >= 50 && t < 54) || (t >= 100 && t < 104) || (t >= 110 && t < 260) ||
                       (t >= 500 && t < 1300) || (t >= 1500 && t < 2299);
        if (bit != raw) {
            ext_irq(&s);
            raw = bit;
        }
        service(&s, t, bit);
        if (stable != s.stable || t % 20 == 0)
            printf("%u,%u,%u,%u,%u,%u\n", t, s.stable, s.led, s.second, s.duty, s.actions);
        stable = s.stable;
        if (t == 90)
            assert(!s.led && !s.actions);
        if (t == 280)
            assert(s.duty == 25 && s.actions == 1);
        if (t == 1320)
            assert(s.second == 1 && s.actions == 2);
    }
    assert(s.actions == 3 && s.duty == 50 && s.led && s.second);
    fprintf(stderr, "OK: 4 ms bounce ignored, 150 / 800 / 799 ms classified\n");
}
