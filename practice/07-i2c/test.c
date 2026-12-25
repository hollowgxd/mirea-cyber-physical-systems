#include <stdio.h>
#include <assert.h>
#include "logic.c"
static int k;
// Проверяет запрошенную частоту 100 кГц. Реальные импульсы на SCL здесь не формируются.
static void master(unsigned hz) {
    assert(hz == 100000);
}

// Сверяет адрес устройства 0x48 и три байта записи: номер регистра 02, затем 14 00. Возвращает
// подтверждение успешной передачи.
static int write_reg(uint8_t a, const uint8_t *b, unsigned n) {
    assert(a == 0x48 && n == 3 && b[0] == 2 && b[1] == 0x14 && !b[2]);
    puts("WRITE addr=48 reg=02 bytes=14 00 ACK");
    return 1;
}

// Подменяет ответы датчика заранее заданными словами. Значение −1 в массиве означает отсутствие
// подтверждения, а 0xFF80 — настоящий ответ с отрицательной температурой.
static int read_reg(uint8_t a, uint8_t reg, uint8_t *b) {
    assert(a == 0x48 && !reg);
    int values[] = {0x1880, 0xff80, -1, 0x1900};
    int u = values[k++];
    if (u < 0)
        return 0;
    b[0] = (uint8_t)(u >> 8);
    b[1] = (uint8_t)u;
    return 1;
}

// Проверяет установку порога, чтение 24,5 и −0,5 °C, ошибку на третьей секунде и восстановление
// на четвёртой. После ошибки проверяет код возврата, а не только сохранённое число.
int main(void) {
    Thermometer tmp = {.master = master, .write = write_reg, .write_read = read_reg};
    init_i2c(&tmp);
    assert(set_low(&tmp, 20 * 16) == 1);
    assert(set_low(&tmp, 2048) == -2);
    int expected[] = {0, 392, -8, -8, 400};
    for (unsigned t = 0; t <= 4000; t++) {
        int r = update_temp(&tmp, t);
        if (!t || t % 1000) {
            assert(!r);
            continue;
        }
        assert(tmp.units == expected[t / 1000]);
        if (t == 3000) {
            assert(r < 0);
            printf("%u ms NACK, sample invalid\n", t);
        } else {
            assert(r == 1);
            printf("%u ms %.4f degC\n", t, tmp.units / 16.0);
        }
    }
    assert(k == 4);
    fprintf(stderr, "OK: write, positive, negative, NACK and recovery\n");
}
