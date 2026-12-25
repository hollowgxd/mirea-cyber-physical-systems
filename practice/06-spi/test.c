#include <stdio.h>
#include <assert.h>
#include "logic.c"
static uint8_t tx[4], pending;
static unsigned active, n;
// Проверяет, что при запуске запрошены 1 МГц и режим 0. Эта заглушка не создаёт физический
// сигнал SCK.
static void configure(unsigned hz, unsigned mode) {
    assert(hz == 1000000 && mode == 0);
}

// Имитирует выбор микросхемы. При начале новой посылки обнуляет счётчик байтов, чтобы не
// смешать соседние обращения к памяти.
static void cs(unsigned on) {
    active = on;
    if (on)
        n = 0;
}

// Запоминает байт на линии MOSI. При получении четвёртого байта проверяет последовательность 03
// 12 34 FF и возвращает 0x3A как ответ памяти на линии MISO.
static uint8_t exchange(uint8_t v) {
    assert(active && n < 4);
    tx[n++] = v;
    if (n == 4) {
        assert(tx[0] == 3 && tx[1] == 0x12 && tx[2] == 0x34 && tx[3] == 0xff);
        return 0x3a;
    }
    return 0;
}

// Оставляет один байт в pending для следующего шага теста. Это замена запуска асинхронного
// обмена, а не очередь произвольной длины.
static void enqueue(uint8_t b) {
    pending = b;
}

// Читает адрес 0x1234 опросом и через четыре прерывания. Сверяет ответы, отказ при повторном
// пуске и снятие CS в конце.
int main(void) {
    Spi s = {.configure = configure, .select = cs, .transfer = exchange, .start_byte = enqueue};
    init_spi(&s);
    unsigned a = read_poll(&s, 0x1234);
    assert(a == 0x3a && !active);
    printf("POLL address=1234 data=%02X bytes=%u\n", a, n);
    assert(start_read(&s, 0x1234));
    assert(!start_read(&s, 0));
    for (unsigned i = 0; i < 4; i++) {
        assert(!s.ready);
        uint8_t rx = exchange(pending);
        printf("IRQ%u MOSI=%02X MISO=%02X\n", i + 1, pending, rx);
        spi_rx_irq(&s, rx);
    }
    assert(!active && s.ready && a == s.value);
    printf("IRQ  address=1234 data=%02X bytes=%u\n", s.value, n);
    fprintf(stderr, "OK: 2 matching reads, 4 bytes, busy condition, CS released\n");
}
