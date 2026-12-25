#include <stdio.h>
#include <assert.h>
#include "logic.c"
// Проверяет 1000 событий таймера, заполнение ШИМ, углы привода и пять интервалов с переходом
// через 65535. Последние проверки охватывают нулевой интервал и ограничение угла.
int main(void) {
    volatile uint32_t ms = 0;
    for (int j = 0; j < 1000; j++)
        timer_irq(&ms);
    assert(ms == 1000);
    puts("duty_pct,led_ccr,angle_deg,servo_us,cap_ticks,cap_hz");
    for (unsigned i = 0; i < 5; i++) {
        Timer a = pwm_led(25 * i), b = pwm_servo(45 * i);
        assert(a.ccr == 250 * i && a.arr == 999 && b.arr == 19999);
        assert(b.ccr == 1000 + 250 * i);
        unsigned ticks = 500U << i;
        unsigned hz = capture_hz(65300, (uint16_t)(65300 + ticks));
        assert(hz == 1000000U / ticks);
        printf("%u,%u,%u,%u,%u,%u\n", 25 * i, a.ccr, 45 * i, b.ccr, ticks, hz);
    }
    assert(!capture_hz(4, 4) && pwm_servo(181).ccr == 2000);
    fprintf(stderr, "OK: 1000 ticks, PWM endpoints, 5 wrapped captures, zero period\n");
}
