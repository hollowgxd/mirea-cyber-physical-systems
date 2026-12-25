/* Только для изучения регистров в виртуальной памяти. Не прошивка.
 * Без загрузочного кода, реальной калибровки и внешних исполнительных механизмов.
 * Карта адресов STM32F107 (RM0008). Запуск: python probe.py */
#include "logic.c"
// Здесь по числовому адресу читается или записывается 32-разрядное значение. В опыте память
// выделяет probe.py.
#define REG(a) (*(volatile uint32_t *)(uintptr_t)(a))
#define RCC 0x40021000u
#define A 0x40010800u
#define B 0x40010C00u
#define C 0x40011000u
#define D 0x40011400u
#define TIM1 0x40012C00u
#define TIM2 0x40000000u
#define TIM3 0x40000400u
#define TIM4 0x40000800u
#define ADC1 0x40012400u
#define I2C1 0x40005400u
#define UART2 0x40004400u
#define NVIC0 0xE000E100u
static Time ticks;
static Light control;
static uint32_t last500;
static LCD panel;
static unsigned sample;
// Выбирает младший или старший регистр настройки GPIO в зависимости от номера вывода. Меняет
// только его четыре бита: сначала очищает это поле, затем записывает cfg.
void pin(unsigned port, unsigned bit, unsigned cfg) {
    unsigned addr = port + 4 * (bit / 8), shift = (bit % 8) * 4;
    REG(addr) = (REG(addr) & ~(15u << shift)) | (cfg << shift);
}

// Задаёт предделитель PSC и верхнюю границу ARR. В режиме ШИМ включает первый канал, а для TIM1
// дополнительно открывает главный выход MOE. В другом режиме разрешает прерывание обновления.
static void timer(unsigned t, uint32_t psc, uint32_t arr, int pwm) {
    REG(t + 0x28) = psc;
    REG(t + 0x2c) = arr;
    if (pwm) {
        REG(t + 0x18) = (6u << 4) | (1u << 3);
        REG(t + 0x20) = 1;
        if (t == TIM1)
            REG(t + 0x44) = (1u << 15);
    }
    REG(t + 0x14) = 1;
    REG(t + 0x10) = 0;
    REG(t + 0x0c) = pwm ? 0 : 1;
    REG(t + 0x00) = 0x81;
}

// Раскладывает настройки по адресам виртуальных регистров RCC, GPIO, таймеров, USART2, I²C1,
// АЦП и NVIC. Флаг готовности HSI выставляет тест. Полной процедуры запуска физического МК
// здесь нет.
uint32_t init_virtual(void) {
    REG(RCC) |= 1u;
    if (!(REG(RCC) & 2u))
        return 0; // стенд отдельно задаёт флаг готовности HSI
    REG(RCC + 4) = 0;
    REG(RCC + 0x18) = 1u | (15u << 2) | (1u << 9) | (1u << 11);
    REG(RCC + 0x1c) = 7u | (1u << 17) | (1u << 21);
    Config c = configure();
    pin(B, 0, 2);
    pin(C, 13, 8);
    REG(C + 0x0c) |= 1u << 13;
    for (unsigned i = 2; i <= 7; i++)
        pin(D, i, 2);
    pin(A, 6, 10);
    pin(A, 8, 10);
    pin(A, 0, 0);
    pin(A, 2, 10);
    pin(A, 3, 4);
    pin(B, 6, 14);
    pin(B, 7, 14);
    timer(TIM2, c.psc2, c.arr2, 0);
    timer(TIM4, c.psc4, c.arr4, 0);
    timer(TIM3, c.psc3, c.arr3, 1);
    timer(TIM1, c.psc1, c.arr1, 1);
    REG(TIM1 + 0x34) = pulse_us(90);
    REG(TIM3 + 0x34) = 0;
    REG(UART2 + 8) = c.brr2;
    REG(UART2 + 0xc) = (1u << 13) | (1u << 3) | (1u << 2);
    REG(I2C1 + 4) = 8;
    REG(I2C1 + 0x1c) = 40;
    REG(I2C1 + 0x20) = 9;
    REG(I2C1) = 1;
    REG(ADC1 + 0x10) = 5;
    REG(ADC1 + 0x34) = 0; // IN0: только модель данных
    // В STM32F107 номера 28 и 30 здесь относятся к TIM2 и TIM4. Нумерацию прерываний нельзя
    // переносить на другой МК.
    REG(NVIC0) = (1u << 28) | (1u << 30);
    return c.core_hz;
}

// Проверяет флаг обновления TIM2 и сбрасывает его. Каждые полсекунды инвертирует состояние PB0,
// записывая в младшую или старшую половину BSRR.
void TIM2_IRQHandler(void) {
    if (!(REG(TIM2 + 0x10) & 1))
        return;
    REG(TIM2 + 0x10) = 0;
    tim2_update(&ticks);
    last500 ^= 1u;
    REG(B + 0x10) = last500 ? 1u : (1u << 16);
}

// После события TIM4 обновляет миллисекунды, читает активную нулём кнопку PC13 и выводит маску
// на PD2–PD5. Одновременно записывает новое значение яркости в TIM3_CCR1.
void TIM4_IRQHandler(void) {
    if (!(REG(TIM4 + 0x10) & 1))
        return;
    REG(TIM4 + 0x10) = 0;
    tim4_update(&ticks);
    unsigned down = !(REG(C + 8) & (1u << 13));
    unsigned mask = traffic(&control, ticks.ms, down);
    REG(D + 0xc) = (REG(D + 0xc) & ~60u) | (mask << 2);
    REG(TIM3 + 0x34) = fade(ticks.ms);
}

// Проверяет флаг готовности АЦП, берёт младшие 12 бит и вычисляет импульс для TIM1 и текст
// дисплея. Возвращает милливольты. Ноль также возможен при отсутствии нового результата.
unsigned sample_update(void) {
    if (!(REG(ADC1) & 2u))
        return 0;
    sample = REG(ADC1 + 0x4c) & 0xfffu;
    REG(TIM1 + 0x34) = pulse_us(knob_deg(sample));
    show(&panel, ticks.ms, sample);
    return mv(sample);
}

// Позволяет тесту прочитать один символ из двухстрочного буфера. Деление на 16 выбирает строку,
// остаток — столбец. За пределами 32 позиций возвращает ноль.
unsigned lcd_char(unsigned i) {
    return i < 32 ? (uint8_t)panel.line[i / 16][i % 16] : 0;
}

// Упаковывает два счётчика в одно число только для короткого опыта. При 1000 мс и двух событиях
// по полсекунды ожидается 21000. Это не время в миллисекундах.
unsigned state(void) {
    return ticks.ms + 10000 * ticks.half_ticks;
}
