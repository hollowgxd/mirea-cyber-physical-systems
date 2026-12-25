#include <stdint.h>
typedef struct {
    volatile unsigned pending, masked;
    uint32_t changed, down_at;
    unsigned raw, stable, led, second, duty, actions;
} Button;
/* PA0 (EXT_INT1): высокий уровень -> IRQ28. На плате masked=1
 * соответствует NVIC_DisableIRQ, а не только записи флага. */
// Отмечает запрос от PA0 и временно блокирует повторные вызовы. Пока уровень высокий, одно
// удержание могло бы вызвать много прерываний. В этой модели masked — флаг, а не запись в
// регистр NVIC.
void ext_irq(Button *s) {
    if (s->masked)
        return;
    s->masked = 1;
    s->pending = 1;
}

// Раз в миллисекунду проверяет вход, ждёт 20 мс без изменений и запоминает начало нажатия. При
// отпускании различает короткое и длинное нажатия. Ровно 800 мс уже относится к длинному.
void service(Button *s, uint32_t now, unsigned down) {
    if (s->pending || down != s->raw) {
        s->pending = 0;
        s->changed = now;
        s->raw = down;
    }
    // Отсчёт начинается заново при каждом изменении уровня, даже если подтверждённое состояние
    // то же.
    if (now - s->changed < 20)
        return;
    /* Перед разрешением IRQ очистить pending в NVIC. */
    if (!down)
        s->masked = 0;
    if (s->raw == s->stable)
        return;
    s->stable = s->raw;
    if (s->stable) {
        s->down_at = now;
        s->led ^= 1;
    } else {
        ++s->actions;
        if (now - s->down_at >= 800)
            s->second ^= 1;
        else
            // Остаток от деления на 125 даёт цикл 0 → 25 → 50 → 75 → 100 → 0 процентов.
            s->duty = (s->duty + 25) % 125;
    }
}
