#include <stdint.h>
/* RX ISR -> кольцо -> основной цикл. Конфигурация: 115200, 8N1. */
typedef struct {
    volatile unsigned head, tail, overflow;
    char data[64], line[32];
    unsigned n, drop, led, pwm, adc;
} Console;
// Принимает один символ и кладёт его в кольцевой буфер. Если следующий индекс записи совпал с
// tail, места нет. Из 64 ячеек можно занять 63: одна нужна, чтобы отличить полное кольцо от
// пустого.
void uart_rx_isr(Console *s, char ch) {
    // Остаток от деления переводит индекс 63 обратно в 0.
    unsigned next = (s->head + 1) % 64;
    if (next == s->tail) {
        s->overflow = 1;
        return;
    }
    s->data[s->head] = ch;
    s->head = next;
}

// Сравнивает две строки посимвольно до первого отличия или конца. Возвращает единицу только при
// полном совпадении, в том числе по длине.
static int same(const char *a, const char *b) {
    while (*a && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

// Разбирает собранную строку. LED ON и LED OFF переключают флаг, ADC? запрашивает вывод
// значения, PWM принимает целое число 0–100. Пока не проверены все цифры, старое значение PWM
// не меняется.
static int command(Console *s) {
    const char *p = s->line;
    if (same(p, "LED ON")) {
        s->led = 1;
        return 1;
    }
    if (same(p, "LED OFF")) {
        s->led = 0;
        return 1;
    }
    if (same(p, "ADC?"))
        return 2;
    if (p[0] == 'P' && p[1] == 'W' && p[2] == 'M' && p[3] == ' ' && p[4]) {
        unsigned v = 0;
        for (p += 4; *p; ++p) {
            if (*p < '0' || *p > '9')
                return -1;
            // При вводе 65 сначала получаем 6, затем 6 × 10 + 5. Вычитание кода символа нуля
            // даёт цифру.
            v = 10 * v + (*p - '0');
            if (v > 100)
                return -1;
        }
        s->pwm = v;
        return 1;
    }
    return -1;
}
/* 0 — ждём данные, 1 — OK, 2 — вывести ADC, −1 — ошибка. */
// Забирает символы из кольца до конца строки. Пустую часть пары CR и LF пропускает. При
// переполнении отбрасывает испорченную команду до разделителя, иначе её хвост можно принять за
// новую команду.
int poll(Console *s) {
    // Потерянный байт восстановить нельзя. Начинать разбор следующей команды можно только после
    // перевода строки.
    if (s->overflow) {
        s->tail = s->head;
        s->overflow = 0;
        s->n = 0;
        s->drop = 1;
        return -1;
    }
    while (s->tail != s->head) {
        char ch = s->data[s->tail];
        s->tail = (s->tail + 1) % 64;
        if (ch == '\r' || ch == '\n') {
            if (s->drop) {
                s->drop = s->n = 0;
                return -1;
            }
            if (!s->n)
                continue;
            // Дописываем нулевой байт, чтобы строковые операции не читали за концом команды.
            s->line[s->n] = 0;
            s->n = 0;
            return command(s);
        }
        if (!ch || s->n >= sizeof(s->line) - 1)
            s->drop = 1;
        else if (!s->drop)
            s->line[s->n++] = ch;
    }
    return 0;
}
