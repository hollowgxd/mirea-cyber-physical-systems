/* Настройки UART1: тактирование 80 МГц, без деления на входе.
 * Вызов apply заменяется драйвером платы, здесь работает контроль расчёта. */
#include <stdint.h>
typedef struct {
    unsigned ibrd, fbrd, data, stop, parity;
} UartConfig;
// Рассчитывает делитель UART для 80 МГц и 115200 бод с точностью до 1/64. В apply передаёт
// целую и дробную части, 8 бит данных, 1 стоповый бит и отключённую чётность.
void init_uart(void (*apply)(UartConfig)) {
    // Делитель равен частоте / (16 × скорость). Для 64 долей умножение на 64 и деление на 16
    // дают множитель 4.
    uint32_t div64 = (80000000u * 4u + 115200u / 2) / 115200u;
    apply((UartConfig){div64 / 64, div64 % 64, 8, 1, 0});
}
#ifdef HOST_TEST
#include <assert.h>
#include <stdio.h>
// Проверяет делитель 43 + 26/64 и формат 8N1. Затем считает фактическую скорость по округлённым
// настройкам, чтобы увидеть отличие от 115200 бод.
static void check(UartConfig q) {
    assert(q.ibrd == 43 && q.fbrd == 26 && q.data == 8 && q.stop == 1 && q.parity == 0);
    printf("UART BRD = %u + %u/64; actual %.3f baud\n", q.ibrd, q.fbrd,
           80000000. / (16. * (q.ibrd + q.fbrd / 64.)));
}

// Подставляет функцию check вместо записи в регистры. Так расчёт делителя можно проверить на ПК
// без UART.
int main(void) {
    init_uart(check);
    return 0;
}
#endif
