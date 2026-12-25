#include <stdint.h>
/* Учебная EEPROM с 16-битным адресом и командой READ 03h.
 * Адаптер контроллера: master, CPOL=0, CPHA=0, 8 бит, MSB first. */
typedef struct {
    void (*configure)(unsigned hz, unsigned mode);
    void (*select)(unsigned active);
    uint8_t (*transfer)(uint8_t);
    void (*start_byte)(uint8_t);
    uint8_t frame[4], value;
    volatile unsigned pos, ready;
} Spi;
// Задаёт частоту 1 МГц, режим 0 и снимает выбор памяти. Флаг ready означает, что можно начать
// обмен. Аргумент select обозначает выбор устройства, а не напряжение на CS.
void init_spi(Spi *s) {
    s->configure(1000000, 0);
    s->select(0);
    s->ready = 1;
}

// Читает ячейку с ожиданием каждого байта. Пока память выбрана, отправляет команду READ,
// старший и младший байты адреса, затем 0xFF, чтобы выдать ещё восемь тактов для ответа.
uint8_t read_poll(Spi *s, uint16_t address) {
    s->select(1);
    // Команда READ равна 0x03. Для адреса 0x1234 следующими по линии MOSI пойдут 0x12 и 0x34.
    s->transfer(3);
    s->transfer((uint8_t)(address >> 8));
    s->transfer((uint8_t)address);
    // Приём в SPI идёт вместе с передачей. Значение 0xFF нужно для тактов, само по себе оно не
    // ответ.
    uint8_t v = s->transfer(0xff);
    s->select(0);
    return v;
}

// Готовит ту же посылку, но передаёт только первый байт. Пока ready равен нулю, повторный
// запуск запрещён. Остальные байты будут высланы из обработчика приёма.
int start_read(Spi *s, uint16_t address) {
    if (!s->ready)
        return 0;
    s->frame[0] = 3;
    s->frame[1] = (uint8_t)(address >> 8);
    s->frame[2] = (uint8_t)address;
    s->frame[3] = 0xff;
    s->pos = 0;
    s->ready = 0;
    s->select(1);
    s->start_byte(s->frame[0]);
    return 1;
}

// Получает один байт ответа. После первых трёх запускает передачу следующего байта, после
// четвёртого сохраняет результат, снимает выбор памяти и выставляет ready.
void spi_rx_irq(Spi *s, uint8_t byte) {
    if (s->ready)
        return;
    // Считаем уже принятые байты. Полезные данные приходят только с четвёртым.
    if (++s->pos == 4) {
        s->value = byte;
        s->select(0);
        s->ready = 1;
    } else
        s->start_byte(s->frame[s->pos]);
}
