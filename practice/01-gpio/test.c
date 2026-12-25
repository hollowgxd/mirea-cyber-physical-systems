#include <assert.h>
#include <stdio.h>
#include "logic.c"
// Подаёт короткий ложный импульс и два нажатия. От 1208 до 1228 мс уровень уже устойчив,
// поэтому первый раз скорость меняется в 1228 мс. В конце отдельно проверяется переполнение
// счётчика.
int main(void) {
    Blink s = {0};
    unsigned toggles = 0, changes = 0, prev = 0, fast = 0;
    puts("t_ms,button,stable,fast,led");
    for (unsigned t = 0; t <= 3600; t++) {
        unsigned key =
            (t >= 1200 && t < 1204) || (t >= 1208 && t < 1620) || (t >= 2100 && t < 2400);
        unsigned led = tick(&s, t, key);
        if (led != prev) {
            if (t < 1200)
                assert(t == 500 || t == 1000);
            if (t > 1228 && t < 2120)
                assert((t - 1228) % 125 == 0);
            ++toggles;
        }
        if (s.fast != fast) {
            ++changes;
            assert(t == 1228 || t == 2120);
        }
        if (t % 10 == 0 || led != prev || s.fast != fast)
            printf("%u,%u,%u,%u,%u\n", t, key, s.stable, s.fast, led);
        prev = led;
        fast = s.fast;
    }
    assert(changes == 2 && !s.fast && toggles == 11);
    Blink z = {.edge = UINT32_MAX - 249U};
    assert(tick(&z, 250, 0) == 1);
    fprintf(stderr, "OK: 2 presses, 11 edges, timer wrap checked\n");
}
