#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "../project/Core/Inc/main.h"

GPIO_TypeDef mock_gpio_b;
static uint32_t mock_tick;
static uint32_t output_bits;
static GPIO_PinState button_state = GPIO_PIN_SET;

// В тесте на ПК инициализировать микроконтроллер не нужно. Пустая функция заменяет одноимённый
// вызов из HAL, чтобы можно было собрать исходный код прошивки.
void HAL_Init(void) {
}

// Возвращает заданное тестом время в миллисекундах. Благодаря этому не приходится ждать
// окончания каждой фазы в реальном времени.
uint32_t HAL_GetTick(void) {
    return mock_tick;
}

// Сдвигает счётчик mock_tick на ms без паузы на ПК. Так тест заменяет аппаратную задержку.
void HAL_Delay(uint32_t ms) {
    mock_tick += ms;
}

// Проверяет, что программа читает именно PB5, и возвращает состояние кнопки из теста. Нажатие
// моделируется значением RESET.
GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *port, uint16_t pin) {
    assert(port == GPIOB && pin == GPIO_PIN_5);
    return button_state;
}

// Вместо записи на ножки меняет биты переменной output_bits. Операция ИЛИ выставляет выбранные
// биты, И с обратной маской сбрасывает их, не затрагивая остальные.
void HAL_GPIO_WritePin(GPIO_TypeDef *port, uint16_t pin, GPIO_PinState state) {
    assert(port == GPIOB);
    if (state == GPIO_PIN_SET)
        output_bits |= pin;
    else
        output_bits &= ~pin;
}

// Проверяет выбор порта B. Электрический режим вывода и подтяжку эта заглушка не моделирует.
void HAL_GPIO_Init(GPIO_TypeDef *port, GPIO_InitTypeDef *settings) {
    assert(port == GPIOB);
    (void)settings;
}

// Заменяет запуск генератора ответом HAL_OK. По этому тесту нельзя судить о запуске кварца на
// плате.
int HAL_RCC_OscConfig(RCC_OscInitTypeDef *settings) {
    (void)settings;
    return HAL_OK;
}

// Возвращает успешную настройку тактирования без изменения частот ПК. Аргумент latency
// передаётся только для совместимости с HAL.
int HAL_RCC_ClockConfig(RCC_ClkInitTypeDef *settings, uint32_t latency) {
    (void)settings;
    (void)latency;
    return HAL_OK;
}

// Подключаем тот же автомат, что и на плате, но оставляем свой вход в тест.
#define main firmware_main
#include "../project/Core/Src/main.c"
#undef main

// Выставляет время at, обновляет автомат один раз и проверяет, что после шага не включены оба
// зелёных сигнала одновременно.
static void step(uint32_t at) {
    mock_tick = at;
    TrafficController_Update();
    assert(!((output_bits & CAR_GREEN_Pin) && (output_bits & PED_GREEN_Pin)));
}

// Подаёт нажатие на отметке 100 мс и проверяет состояния на границах фаз до 18 с. Это вход в
// тест, а main из прошивки выше переименована в firmware_main.
int main(void) {
    EnterState(TRAFFIC_CAR_GREEN, 0);
    assert((output_bits & (CAR_GREEN_Pin | PED_RED_Pin)) == (CAR_GREEN_Pin | PED_RED_Pin));

    button_state = GPIO_PIN_RESET;
    step(100);
    assert(traffic_state == TRAFFIC_CAR_GREEN);
    step(3000);
    assert(traffic_state == TRAFFIC_CAR_YELLOW);
    button_state = GPIO_PIN_SET;
    step(5000);
    assert(traffic_state == TRAFFIC_ALL_RED_TO_PEDESTRIANS);
    step(6000);
    assert(traffic_state == TRAFFIC_PEDESTRIAN_GREEN);
    step(13000);
    assert(traffic_state == TRAFFIC_PEDESTRIAN_BLINK);
    step(17000);
    assert(traffic_state == TRAFFIC_ALL_RED_TO_CARS);
    step(18000);
    assert(traffic_state == TRAFFIC_CAR_GREEN);
    puts("traffic light state sequence: ok");
    return 0;
}
