#include <stdio.h>
#include <assert.h>
#include "logic.c"
// Перебирает все 4096 входных кодов. Проверяет, что длительность включения не уменьшается с
// ростом кода, не выходит за пределы периода и верна на краях диапазона.
int main(void) {
    unsigned last = 0;
    puts("adc,voltage_V,ccr,soft_ms,delay_ms");
    for (unsigned v = 0; v <= 4095; v++) {
        unsigned high = 0;
        for (unsigned j = 0; j < 10; j++)
            high += led_phase(v, j);
        unsigned out = pwm_compare(v);
        assert(out >= last && out <= 1000);
        assert(high <= 10);
        last = out;
        if (v % 256 == 0 || v == 4095)
            printf("%u,%.3f,%u,%u,%u\n", v, 3.3 * v / 4095, out, high, ramp_interval_ms(v));
    }
    assert(!pwm_compare(0) && pwm_compare(4095) == 1000);
    assert(ramp_interval_ms(0) == 100 && ramp_interval_ms(4095) == 5);
    fprintf(stderr, "OK: 4096 ADC codes, monotone PWM, endpoints\n");
}
