/* Включить в пользовательские секции проекта STM32CubeIDE.
 * Настроить в CubeMX: PA3 = ADC1_IN3, PD7 = Output, метка LED.
 * Указать действительные имена экспортированных дескрипторов. */
#include "main.h"
#include <stdint.h>
extern ADC_HandleTypeDef hadc1;
// Определяет, горит ли светодиод в данной фазе программной ШИМ. Например, для половины яркости
// выход активен в фазах 0–4 из десяти. Здесь возвращается уровень, а не процент.
extern unsigned led_phase(uint16_t, unsigned);
// Вызывается из цикла STM32. Раз в 10 мс пробует прочитать ADC1, а на каждом новом
// миллисекундном такте задаёт уровень PD7. Десять фаз по 1 мс дают 100 Гц при регулярном
// вызове. После неудачного чтения остаётся старый код.
void led_update(void) {
    static uint16_t value;
    static uint32_t previous;
    uint32_t t = HAL_GetTick();
    if (t == previous)
        return;
    previous = t;
    // Измерение привязано к точному тику. Если надолго заблокировать цикл, этот опрос можно
    // пропустить.
    if (t % 10U == 0U && HAL_ADC_Start(&hadc1) == HAL_OK) {
        if (HAL_ADC_PollForConversion(&hadc1, 1) == HAL_OK)
            value = (uint16_t)HAL_ADC_GetValue(&hadc1);
        HAL_ADC_Stop(&hadc1);
    }
    HAL_GPIO_WritePin(LED_GPIO_Port, LED_Pin,
                      led_phase(value, t % 10) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}
