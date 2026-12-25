/* Одно чтение GPIO раз в 1 мс. Логическая 1 означает нажатие. */
#include <stdint.h>
typedef struct {
    uint32_t since, edge;
    unsigned raw, stable, fast, led;
} Blink;

// Обрабатывает один опрос кнопки в момент now, мс. Меняет скорость только после 20 мс
// устойчивого нажатия. Переключение уровня каждые 500 или 125 мс даёт полный цикл мигания за 1
// с или 0,25 с.
unsigned tick(Blink *s, uint32_t now, unsigned pressed) {
    // Каждый скачок уровня заново запускает отсчёт 20 мс.
    if (pressed != s->raw) {
        s->raw = pressed;
        s->since = now;
    }
    if (s->stable != s->raw && now - s->since >= 20U) {
        s->stable = s->raw;
        if (s->stable) {
            // Исключающее ИЛИ с единицей меняет 0 на 1 и 1 на 0 ровно один раз за нажатие.
            s->fast ^= 1U;
            s->edge = now;
        }
    }
    uint32_t half = s->fast ? 125U : 500U;
    if (now - s->edge >= half) {
        // Добавляем полупериод к прошлому сроку, чтобы небольшое опоздание не сдвигало весь
        // график.
        s->edge += half;
        s->led ^= 1U;
    }
    return s->led;
}
