#include <assert.h>
#include <stdio.h>
#include "logic.c"
// В течение секунды подаёт активный уровень на каждом шаге, затем отпускает кнопку. Должно
// получиться одно длинное нажатие, а после отпускания вход снова разрешён.
int main(void) {
    Button s = {0};
    for (unsigned t = 0; t < 1500; t++) {
        if (t < 1000)
            ext_irq(&s); /* активный уровень даже после IRQ */
        service(&s, t, t < 1000);
        if (t >= 20 && t < 1000)
            assert(s.led && s.masked && s.stable);
    }
    assert(s.actions == 1 && !s.masked && s.second && !s.duty);
    puts("1000 ms high: 1 action; released and unmasked.");
    return 0;
}
