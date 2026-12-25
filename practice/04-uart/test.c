#include <assert.h>
#include <stdio.h>
#include "logic.c"
// Имитирует ввод команды с клавиатуры: передаёт буквы по одной, дописывает CR и LF и читает
// ответ. Второй вызов poll должен показать отсутствие второй команды.
static int send(Console *c, const char *cmd) {
    printf("> %s\n", cmd);
    while (*cmd)
        uart_rx_isr(c, *cmd++);
    uart_rx_isr(c, '\r');
    uart_rx_isr(c, '\n');
    int r = poll(c);
    if (r == 2)
        printf("ADC=%u\n", c->adc);
    else
        printf("%s LED=%u PWM=%u\n", r == 1 ? "OK" : "ERROR", c->led, c->pwm);
    assert(poll(c) == 0);
    return r;
}

// Проверяет допустимые команды, ошибки в числе, переполнение строки и кольца. После потери
// данных повторяет ADC?, чтобы убедиться, что консоль снова принимает команды.
int main(void) {
    Console c = {.adc = 2048};
    puts("UART model: 115200 8N1 READY");
    assert(send(&c, "LED ON") == 1 && c.led);
    assert(send(&c, "PWM 65") == 1 && c.pwm == 65);
    assert(send(&c, "ADC?") == 2);
    assert(send(&c, "PWM 101") == -1 && c.pwm == 65);
    assert(send(&c, "PWM -1") == -1 && c.pwm == 65);
    assert(send(&c, "LED OFF") == 1 && !c.led);
    assert(send(&c, "UNKNOWN") == -1);
    assert(send(&c, "PWM 100") == 1);
    assert(send(&c, "PWM 0") == 1);
    assert(send(&c, "123456789012345678901234567890123") == -1);
    for (int i = 0; i < 66; i++)
        uart_rx_isr(&c, 'z');
    assert(poll(&c) == -1);
    uart_rx_isr(&c, '\n');
    assert(poll(&c) == -1);
    assert(send(&c, "ADC?") == 2);
    fprintf(stderr, "OK: commands, CRLF, 0..100, line and ring overflow, recovery\n");
}
