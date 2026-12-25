#include <stdint.h>
// Определяет паузу между шагами изменения яркости: 100 мс при нулевом коде и 5 мс при 4095.
// Передавай только код в пределах 0–4095: вычитание беззнаковое.
extern uint16_t ramp_interval_ms(uint16_t adc);
typedef struct {
    uint32_t prev;
    unsigned pos;
} Ramp;
// Возвращает яркость в процентах. Позиции 0–100 дают подъём, 101–199 — спад. Переменная prev
// сдвигается на целое число шагов, поэтому остаток времени не теряется.
unsigned ramp_step(Ramp *s, uint32_t now, uint16_t adc) {
    unsigned ms = ramp_interval_ms(adc);
    uint32_t elapsed = (now - s->prev) / ms;
    // При 23 прошедших миллисекундах и шаге 5 мс учитываем четыре шага, а 3 мс оставляем.
    s->prev += elapsed * ms;
    s->pos = (s->pos + elapsed % 200) % 200;
    return s->pos <= 100 ? s->pos : 200 - s->pos;
}
#ifdef HOST_TEST
#include <assert.h>
#include <stdio.h>
// Сравнивает две независимые развёртки за 20 секунд модельного времени. На отметке 500 мс
// быстрая уже достигает 100 %, а медленная — лишь 5 %.
int main(void) {
    Ramp a = {0}, b = {0};
    puts("t_ms,slow_pct,fast_pct");
    for (unsigned t = 0; t <= 20000; t++) {
        unsigned slow = ramp_step(&a, t, 0), fast = ramp_step(&b, t, 4095);
        assert(slow <= 100 && fast <= 100);
        if (t == 500)
            assert(slow == 5 && fast == 100);
        if (t == 10000)
            assert(slow == 100 && !fast);
        if (t == 20000)
            assert(!slow && !fast);
        if (t % 20 == 0)
            printf("%u,%u,%u\n", t, slow, fast);
    }
    return 0;
}
#endif
