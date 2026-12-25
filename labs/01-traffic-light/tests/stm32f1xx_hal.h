#ifndef STM32F1XX_HAL_H
#define STM32F1XX_HAL_H

#include <stdint.h>

typedef struct {
    int unused;
} GPIO_TypeDef;
typedef enum { GPIO_PIN_RESET = 0, GPIO_PIN_SET = 1 } GPIO_PinState;
typedef struct {
    uint32_t Pin;
    uint32_t Mode;
    uint32_t Pull;
    uint32_t Speed;
} GPIO_InitTypeDef;
typedef struct {
    uint32_t OscillatorType;
    uint32_t HSEState;
    uint32_t HSEPredivValue;
    uint32_t HSIState;
    struct {
        uint32_t PLLState, PLLSource, PLLMUL;
    } PLL;
} RCC_OscInitTypeDef;
typedef struct {
    uint32_t ClockType;
    uint32_t SYSCLKSource;
    uint32_t AHBCLKDivider;
    uint32_t APB1CLKDivider;
    uint32_t APB2CLKDivider;
} RCC_ClkInitTypeDef;

extern GPIO_TypeDef mock_gpio_b;
#define GPIOB (&mock_gpio_b)
#define GPIO_PIN_0 (1U << 0)
#define GPIO_PIN_1 (1U << 1)
#define GPIO_PIN_2 (1U << 2)
#define GPIO_PIN_3 (1U << 3)
#define GPIO_PIN_4 (1U << 4)
#define GPIO_PIN_5 (1U << 5)
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_INPUT 2U
#define GPIO_NOPULL 0U
#define GPIO_PULLUP 1U
#define GPIO_SPEED_FREQ_LOW 0U
#define RCC_OSCILLATORTYPE_HSE 1U
#define RCC_HSE_ON 1U
#define RCC_HSE_PREDIV_DIV1 1U
#define RCC_HSI_ON 1U
#define RCC_PLL_ON 1U
#define RCC_PLLSOURCE_HSE 1U
#define RCC_PLL_MUL9 9U
#define RCC_CLOCKTYPE_HCLK 1U
#define RCC_CLOCKTYPE_SYSCLK 2U
#define RCC_CLOCKTYPE_PCLK1 4U
#define RCC_CLOCKTYPE_PCLK2 8U
#define RCC_SYSCLKSOURCE_PLLCLK 1U
#define RCC_SYSCLK_DIV1 1U
#define RCC_HCLK_DIV2 2U
#define RCC_HCLK_DIV1 1U
#define FLASH_LATENCY_2 2U
#define HAL_OK 0
// Заглушка для теста. На плате так включают тактирование порта B.
#define __HAL_RCC_GPIOB_CLK_ENABLE() ((void)0)
// Для теста на ПК эта команда ничего не делает. На МК она запрещает маскируемые прерывания.
#define __disable_irq() ((void)0)

// В тесте на ПК инициализировать микроконтроллер не нужно. Пустая функция заменяет одноимённый
// вызов из HAL, чтобы можно было собрать исходный код прошивки.
void HAL_Init(void);
// Возвращает заданное тестом время в миллисекундах. Благодаря этому не приходится ждать
// окончания каждой фазы в реальном времени.
uint32_t HAL_GetTick(void);
// Сдвигает счётчик mock_tick на ms без паузы на ПК. Так тест заменяет аппаратную задержку.
void HAL_Delay(uint32_t ms);
// Проверяет, что программа читает именно PB5, и возвращает состояние кнопки из теста. Нажатие
// моделируется значением RESET.
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin);
// Вместо записи на ножки меняет биты переменной output_bits. Операция ИЛИ выставляет выбранные
// биты, И с обратной маской сбрасывает их, не затрагивая остальные.
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state);
// Проверяет выбор порта B. Электрический режим вывода и подтяжку эта заглушка не моделирует.
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *settings);
// Заменяет запуск генератора ответом HAL_OK. По этому тесту нельзя судить о запуске кварца на
// плате.
int HAL_RCC_OscConfig(RCC_OscInitTypeDef *settings);
// Возвращает успешную настройку тактирования без изменения частот ПК. Аргумент latency
// передаётся только для совместимости с HAL.
int HAL_RCC_ClockConfig(RCC_ClkInitTypeDef *settings, uint32_t latency);

#endif
