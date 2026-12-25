/* STM32F107: переносимая логика и цифровая модель входов/выходов.
 * Ни один тест не требует подключения платы или доступа к периферии. */
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t core_hz, apb_hz, psc2, arr2, psc4, arr4, psc3, arr3, psc1, arr1, brr2;
    uint32_t gpio_b_crl, odr_b;
} Config;

// Собирает параметры для внутреннего генератора 8 МГц без PLL. Здесь только структура с
// настройками. Запись этих значений по адресам регистров показана отдельно в probe.c.
Config configure(void) {
    // HSI = 8 МГц, без PLL; AHB и обе APB с делителем 1.
    Config c = {8000000, 8000000, 799, 4999, 7, 999, 7, 999, 7, 19999, 0, 0, 0};
    c.brr2 = (c.apb_hz + 57600u) / 115200u;
    c.gpio_b_crl = (c.gpio_b_crl & ~15u) | 2u; // PB0: push-pull, 2 МГц
    return c;
}

// Меняет бит 0 модели регистра ODR порта B. Операции с маской позволяют оставить остальные
// выводы порта без изменений.
void led_write(Config *c, int on) {
    if (on)
        c->odr_b |= 1u;
    else
        c->odr_b &= ~1u;
}

// Определяет, прошли ли ms миллисекунд после t. Беззнаковая разность now − t остаётся верной
// при переходе счётчика через ноль, пока не истёк полный оборот счётчика.
unsigned elapsed(uint32_t now, uint32_t t, uint32_t ms) {
    return (uint32_t)(now - t) >= ms;
}
typedef struct {
    unsigned raw, stable;
    uint32_t since;
} Key;
// Запоминает момент последней перемены сырого входа. Признаёт изменение спустя 25 мс и
// возвращает единицу только в момент подтверждённого нажатия, а не всё время удержания.
int press(Key *b, unsigned down, uint32_t now) {
    if (b->raw != down) {
        b->raw = down;
        b->since = now;
    }
    if (b->stable != down && elapsed(now, b->since, 25)) {
        b->stable = down;
        return down != 0;
    }
    return 0;
}
enum Phase { RED, RED_YELLOW, GREEN, YELLOW, WALK };
typedef struct {
    enum Phase phase;
    uint32_t since;
    unsigned pending;
    Key key;
} Light;
// Биты 0,1,2 — красный, жёлтый, зелёный; бит 3 — зелёный пешехода.
// Выполняет один шаг светофора. Заявка не обрывает текущую фазу: после жёлтого появляется WALK.
// Маска 9 означает красный для машин и зелёный для пешеходов, то есть биты 0 и 3.
unsigned traffic(Light *s, uint32_t now, int button) {
    static const unsigned duration[] = {5000, 2000, 5000, 2000, 5000};
    // Индекс в массиве совпадает с номером фазы. Например, 3 = 1 + 2 включает красный и жёлтый.
    static const unsigned mask[] = {1, 3, 4, 2, 9};
    if (press(&s->key, button, now) && s->phase != WALK)
        s->pending = 1;
    if (elapsed(now, s->since, duration[s->phase])) {
        s->since = now;
        if (s->phase == YELLOW && s->pending) {
            s->pending = 0;
            s->phase = WALK;
        } else if (s->phase == WALK)
            s->phase = RED_YELLOW;
        else
            s->phase = (enum Phase)((s->phase + 1) % 4);
    }
    return mask[s->phase];
}

typedef struct {
    uint32_t ms, half_ticks;
    unsigned leds;
} Time;
// Обрабатывает очередную миллисекунду. Через 250, 500 и 1000 мс инвертирует соответствующие
// биты. Полный цикл светодиода требует двух инверсий.
void tim4_update(Time *t) {
    // Инверсии каждые 250, 500 и 1000 мс: полный период вдвое больше.
    ++t->ms;
    if (t->ms % 250 == 0)
        t->leds ^= 1;
    if (t->ms % 500 == 0)
        t->leds ^= 2;
    if (t->ms % 1000 == 0)
        t->leds ^= 4;
}

// Увеличивает отдельный счётчик полусекунд. Не прибавляет миллисекунды повторно: их уже считает
// tim4_update.
void tim2_update(Time *t) {
    ++t->half_ticks;
}

// Строит треугольный закон изменения яркости: за тысячу отсчётов значение растёт от 0 до 1000,
// за следующую тысячу уменьшается до нуля.
unsigned fade(unsigned tick) {
    unsigned v = tick % 2000;
    return v > 1000 ? 2000 - v : v;
}

// Прибавляет или вычитает 50 из 1000 тактов, то есть пять процентных пунктов. Одновременное
// нажатие двух кнопок не меняет яркость. На границах результат ограничен.
unsigned adjust(unsigned duty, int up, int down) {
    if (up == down)
        return duty;
    if (up)
        return duty > 950 ? 1000 : duty + 50;
    return duty < 50 ? 0 : duty - 50;
}

// Пересчитывает допустимый угол 0–180° в длительность импульса сервопривода 1000–2000 мкс. Для
// 90° получается 1500 мкс. Проверку самого угла выполняет вызывающий код.
unsigned pulse_us(unsigned a) {
    return 1000 + (a * 1000u + 90u) / 180u;
}

// Переводит положение ручки из кода 12-разрядного АЦП в угол до 180°. Число 2047 добавляется
// для округления результата, а не для смещения нуля датчика.
unsigned knob_deg(unsigned adc) {
    return (adc * 180u + 2047u) / 4095u;
}

// Связывает код АЦП с паузой между шагами. Чем больше код, тем короче пауза: от 20 до 2 мс. Это
// меняет скорость, но не число заказанных шагов.
unsigned knob_ms(unsigned adc) {
    return 20 - (18u * adc + 2047u) / 4095u;
}
typedef struct {
    unsigned angle, period, left;
    int dir, position;
    uint32_t due;
} Motors;
// Проверяет направление, число шагов, период, занятость и будущую позицию. При успехе сохраняет
// задание и срок первого шага. Сам двигатель в этой функции ещё не движется.
int step_start(Motors *m, int dir, unsigned n, uint32_t now) {
    if (m->left || n == 0 || n > 2000 || (dir != 1 && dir != -1) || m->period < 2 || m->period > 20)
        return 0;
    if ((dir > 0 && m->position > 100000 - (int)n) || (dir < 0 && m->position < -100000 + (int)n))
        return 0;
    m->dir = dir;
    m->left = n;
    m->due = now + m->period;
    return 1;
}

// Если наступил срок, выполняет один расчётный шаг, уменьшает остаток и назначает следующий
// срок. Единица на выходе обозначает событие STEP. Длительность физического импульса здесь не
// формируется.
int step_tick(Motors *m, uint32_t now) {
    // Короткое событие: один фронт STEP. Обратный фронт на следующем тике.
    // | (uint32_t)|Разность в верхней половине диапазона означает, что срок ещё впереди.
    // Интервал должен быть меньше половины оборота таймера.
    if (!m->left || (uint32_t)(now - m->due) >= 0x80000000u)
        return 0;
    m->position += m->dir;
    m->left--;
    m->due += m->period;
    return 1;
}

// Возвращает напряжение в милливольтах для кода 0–4095 при опоре 3300 мВ. Например, код 2048
// после округления даёт 1650 мВ.
unsigned mv(unsigned raw) {
    return (raw * 3300u + 2047u) / 4095u;
}

// Показывает тот же код АЦП в процентах полной шкалы. Это доля диапазона, а не напряжение в
// вольтах.
unsigned pct(unsigned raw) {
    return (raw * 100u + 2047u) / 4095u;
}
typedef struct {
    char line[2][17];
    uint32_t last;
    unsigned draws, init, writes;
} LCD;
// Вписывает ровно len десятичных цифр справа налево, начиная с позиции end. Ширину поля и место
// под него заранее задаёт вызывающая функция. Ведущие нули сохраняются.
void digits(char *end, unsigned n, unsigned len) {
    do {
        *end-- = (char)('0' + n % 10);
        n /= 10;
    } while (--len);
}

// Не чаще раза в 200 мс формирует две строки по 16 символов. Сравнивает новый текст со старым и
// возвращает число изменённых знакомест. Команд реальному ЖК-дисплею эта модель не посылает.
unsigned show(LCD *lcd, uint32_t now, unsigned raw) {
    if (raw > 4095 || (lcd->init && !elapsed(now, lcd->last, 200)))
        return 0;
    lcd->last = now;
    lcd->init = 1;
    char v[2][17] = {"U=0.000 V       ", "ADC=0000  000%  "};
    unsigned u = mv(raw), diff = 0;
    v[0][2] = (char)('0' + u / 1000);
    digits(v[0] + 6, u % 1000, 3);
    digits(v[1] + 7, raw, 4);
    digits(v[1] + 12, pct(raw), 3);
    for (unsigned i = 0; i < 2; ++i)
        for (unsigned j = 0; j < 16; ++j) {
            if (lcd->line[i][j] != v[i][j]) {
                lcd->line[i][j] = v[i][j];
                ++diff;
            }
        }
    if (diff)
        ++lcd->draws;
    lcd->writes += diff;
    return diff;
}

typedef struct {
    char buf[26];
    unsigned len, drop;
    uint32_t last;
} Receiver;
enum Reply { NONE, OK, ERROR, PENDING, STATE };

// Сравнивает ровно n символов без поиска завершающего нуля. Поэтому перед вызовом в decode
// проверяется длина принятой команды.
int eq(const char *a, const char *b, unsigned n) {
    while (n--)
        if (*a++ != *b++)
            return 0;
    return 1;
}

// Читает от одной до четырёх десятичных цифр. Ошибку обозначает числом −1, чтобы её можно было
// отличить от допустимого значения 0.
int number(const char *s, unsigned n) {
    if (n == 0 || n > 4)
        return -1;
    int x = 0;
    while (n--) {
        if (*s < '0' || *s > '9')
            return -1;
        x = x * 10 + (*s++ - '0');
    }
    return x;
}

// Узнаёт STATUS?, SERV и STEP, проверяет разделители и числа. Для перемещения выдаёт PENDING:
// команда принята, но ответ OK допустим только после последнего шага.
int decode(Motors *m, const char *s, unsigned n, uint32_t now) {
    if (n == 7 && eq(s, "STATUS?", 7))
        return STATE;
    if (n == 9 && eq(s, "SERV:", 5) && s[n - 1] == ';') {
        int a = number(s + 5, 3);
        if (a < 0 || a > 180)
            return ERROR;
        m->angle = (unsigned)a;
        return OK;
    }
    if (n >= 11 && n <= 14 && eq(s, "STEP:", 5) && s[8] == ',' && s[n - 1] == ';') {
        int dir = eq(s + 5, "FWD", 3) ? 1 : eq(s + 5, "REV", 3) ? -1 : 0;
        int amount = number(s + 9, n - 10);
        if (amount < 1 || !step_start(m, dir, (unsigned)amount, now))
            return ERROR;
        return PENDING; // OK отправляют по завершении, а не при постановке.
    }
    return ERROR;
}

// Принимает по символу и ждёт точки с запятой или вопросительного знака. После паузы не менее
// 100 мс сбрасывает незаконченный ввод. Переполненную команду пропускает до конца.
int receive(Receiver *r, Motors *m, char c, uint32_t now) {
    if ((r->len || r->drop) && elapsed(now, r->last, 100)) {
        r->len = r->drop = 0;
    }
    r->last = now;
    if (!r->len && !r->drop && (c == '\n' || c == '\r'))
        return NONE;
    // Длинное сообщение нельзя трактовать как корректный короткий префикс. Пропускаем до
    // разделителя.
    if (r->len == sizeof(r->buf))
        r->drop = 1;
    if (!r->drop)
        r->buf[r->len++] = c;
    if (c != ';' && c != '?')
        return NONE;
    int reply = r->drop ? ERROR : decode(m, r->buf, r->len, now);
    r->drop = r->len = 0;
    return reply;
}
// Два виртуальных контроллера и двунаправленная передача 8N1.
typedef struct {
    uint8_t q[64];
    unsigned head, tail, count;
} Link;
// Добавляет один байт в очередь передачи. В ней есть отдельный счётчик count, поэтому в отличие
// от кольца ПР № 4 доступны все 64 позиции.
int push(Link *l, uint8_t v) {
    if (l->count >= 64)
        return 0;
    l->q[l->head] = v;
    l->head = (l->head + 1) % 64;
    l->count++;
    return 1;
}

// Забирает самый старый байт и передвигает индекс чтения по кольцу. Возвращает −1 при пустой
// очереди, чтобы не спутать её с байтом данных 0.
int pop(Link *l) {
    if (!l->count)
        return -1;
    unsigned v = l->q[l->tail];
    l->tail = (l->tail + 1) % 64;
    --l->count;
    return (int)v;
}

// Сначала проверяет, поместится ли вся строка. Только затем отправляет символы по одному без
// завершающего нуля, поэтому при нехватке места у получателя не окажется обрывка ответа.
int send_text(Link *l, const char *s) {
    unsigned n = 0;
    while (s[n])
        n++;
    if (n > 64 - l->count)
        return 0;
    while (*s)
        push(l, (uint8_t)*s++);
    return 1;
}

// Формирует ответ о положении и угле либо короткий OK или ERROR. В позиции сохраняются знак и
// шесть цифр. Вызов для движения отложен до его завершения.
int reply_to(Link *l, const Motors *m, int r) {
    if (r == STATE) {
        char b[] = "A=000 P=+000000";
        digits(b + 4, m->angle, 3);
        if (m->position < 0)
            b[8] = '-';
        digits(b + 14, (unsigned)(m->position < 0 ? -m->position : m->position), 6);
        return send_text(l, b);
    }
    return send_text(l, r == OK ? "OK" : "ERROR");
}
