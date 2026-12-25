#include <cassert>
#include <cstdio>
#include "logic.h"
// Сравнивает режим без запроса и три положения ручки. Проверяет сочетания огней, интервалы
// звука и мигания, переход через ноль счётчика и все 1024 положения потенциометра.
int main() {
    puts("mode,ms,state,pending,R,Y,G,PR,PG,buzzer");
    for (int mode = 0; mode < 4; mode++) {
        Junction c;
        unsigned count = 0, snd = 0, blink = 0, prev = 255, st = 10, req = 0;
        for (unsigned t = 0; t <= 22000; t++) {
            bool key = (t >= 840 && t < 847) || (mode > 0 && t >= 860 && t < 1100);
            unsigned k = mode == 1 ? 0 : mode == 2 ? 512 : 1023;
            unsigned m = c.update(t, key, t < 10001 ? k : 0);
            assert((m & 16) == 0 || (m & 7) == 1);
            assert(!(m & 4) || ((m & 8) && !(m & 16)));
            if (t == 884)
                assert(!c.pending);
            if (t == 885)
                assert(c.pending == (mode != 0));
            if (c.state == Junction::CROSS) {
                ++count;
                if ((m & 32) && !(prev & 32))
                    snd++;
                if ((m & 16) == 0)
                    blink++;
                assert(t >= 10000 && t < 10000 + Junction::span(k));
            }
            if (m != prev || st != c.state || req != c.pending) {
                printf("%d,%u,%u,%u", mode, t, c.state, unsigned(c.pending));
                for (unsigned j = 0; j < 6; j++)
                    printf(",%u", (m >> j) & 1);
                puts("");
            }
            prev = m;
            st = c.state;
            req = c.pending;
        }
        assert(count == (mode == 0 ? 0 : mode == 1 ? 5000 : mode == 2 ? 7502 : 10000));
        assert(blink == (mode ? 1000 : 0));
        assert(snd == (mode == 0 ? 0 : mode == 1 ? 10 : mode == 2 ? 16 : 20));
        fprintf(stderr, "mode=%d walk_ms=%u bursts=%u dark_ms=%u PASS\n", mode, count, snd, blink);
    }
    Junction j;
    j.since = 0xffffff00u;
    j.update(4743, false, 0);
    assert(j.state == Junction::GO);
    j.update(4744, false, 0);
    assert(j.state == Junction::CAUTION);
    for (unsigned v = 1; v <= 1023; v++)
        assert(Junction::span(v) >= Junction::span(v - 1));
    fprintf(stderr, "PASS: wrap, 1024 positions, 88004 ticks\n");
}
