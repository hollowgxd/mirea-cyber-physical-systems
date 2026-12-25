#include <stdint.h>
/* TMP102, обычный 12-разрядный режим, ADD0 на GND. */
enum { ADDRESS = 0x48, TEMP = 0x00, LOW_LIMIT = 0x02 };
typedef struct {
    void (*master)(unsigned hz);
    int (*write)(uint8_t address, const uint8_t *buf, unsigned size);
    int (*write_read)(uint8_t address, uint8_t reg, uint8_t *buf);
    uint32_t previous;
    int32_t units;
} Thermometer;
// Настраивает модель ведущего I²C на 100 кГц. Частота SCL задаёт темп обмена, а период
// измерений раз в секунду задаётся отдельно в update_temp.
void init_i2c(Thermometer *s) {
    s->master(100000);
}

// Записывает нижний порог TMP102 в регистр 0x02. Единица аргумента равна 1/16 °C. Двенадцать
// значащих бит сдвигаются влево на четыре позиции: для 20 °C передаются 14 00 в
// шестнадцатеричной записи.
int set_low(Thermometer *s, int value16) {
    if (value16 < -2048 || value16 > 2047)
        return -2;
    uint16_t u = (uint16_t)((uint16_t)value16 << 4);
    const uint8_t frame[] = {LOW_LIMIT, (uint8_t)(u >> 8), (uint8_t)u};
    return s->write(ADDRESS, frame, 3);
}

// Не чаще одного раза в секунду читает два байта из регистра 0x00. Объединяет 12 бит и
// восстанавливает знак. Возвращает 1 при новом значении, 0 до срока и −1 при ошибке; старое
// значение при этом не стирается.
int update_temp(Thermometer *s, uint32_t now) {
    if (now - s->previous < 1000U)
        return 0;
    s->previous = now;
    uint8_t bytes[2];
    if (!s->write_read(ADDRESS, TEMP, bytes))
        return -1; /* NACK */
    // Пример: байты FF 80 дают двенадцать бит FF8. Нижние четыре бита второго байта
    // отбрасываем.
    int val = (bytes[0] << 4) | (bytes[1] >> 4);
    // Проверяем знаковый бит. Для FF8 имеем 4088 − 4096 = −8, то есть −8 / 16 = −0,5 °C.
    if (val & 0x800)
        val -= 4096;
    s->units = val; /* температура в шестнадцатых долях градуса */
    return 1;
}
