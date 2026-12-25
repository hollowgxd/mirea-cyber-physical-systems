# Контроллеры, интерфейсы и сигналы

[К отчётам](README.md) · [Указатель функций](FUNCTIONS.md)

Внутри STM32 процессор обращается к периферии через AHB и APB. Для связи с отдельной микросхемой используются, например, I²C или SPI. Не у каждого сигнала есть собственный протокол: кнопка даёт логический уровень, потенциометр — напряжение, а ШИМ задаёт долю времени, в течение которой выход активен.

У STM32F107 и микроконтроллера на плате MILUINO одинаковое ядро Cortex-M3. Карты регистров, номера прерываний и функции выводов у микроконтроллеров различаются. В частности, IRQ28 в ПР 5 на MILUINO относится к EXT_INT1, а в примере с TIM2 на STM32F107 — к таймеру.

## Основные работы

### ЛР 1. Светофор с кнопкой

STM32F107VCT6, Cortex-M3. Внешние 8 МГц через PLL ×9 дают 72 МГц. GPIOB на внутренней шине APB2. PB0, PB1, PB2 — огни для машин; PB3, PB4 — для пешеходов. PB5 — вход с подтяжкой вверх. Отдельной линии UART, SPI или I²C нет.

`PB5 → PollButton → pedestrian_request → TrafficController_Update → EnterState → SetLights → PB0…PB4`

[Отчёт](labs/01-traffic-light/REPORT.md) · [`PollButton`](labs/01-traffic-light/project/Core/Src/main.c#L73) · [`TrafficController_Update`](labs/01-traffic-light/project/Core/Src/main.c#L85) · [`EnterState`](labs/01-traffic-light/project/Core/Src/main.c#L41) · [`SetLights`](labs/01-traffic-light/project/Core/Src/main.c#L30)

### ЛР 2. От напряжения к яркости

STM32F107VCT6. PA3 — вход ADC1_IN3, PD7 — выход на светодиод. На вход подаётся напряжение с движка потенциометра. ADC1 и GPIO находятся на APB2. С потенциометра поступает аналоговое напряжение. Программный ШИМ на PD7 — последовательность уровней, а не шина данных.

`PA3 → ADC1 → код 0…4095 → pwm_compare → led_phase → PD7`

[Отчёт](labs/02-adc-pwm/REPORT.md) · [`pwm_compare`](labs/02-adc-pwm/logic.c#L5) · [`led_phase`](labs/02-adc-pwm/logic.c#L13) · [`ramp_interval_ms`](labs/02-adc-pwm/logic.c#L21) · [`ramp_step`](labs/02-adc-pwm/ramp.c#L11) · [`led_update`](labs/02-adc-pwm/stm32_adapter.c#L13)

### ЛР 3. Изображение и траектория XY

Компьютер, Python, Pillow и tkinter. Обязательного микроконтроллера здесь нет. Программа строит текстовую траекторию и сама восстанавливает рисунок по ней. Обмена с контроллером станка нет. G-код — язык команд, а не электрическая шина. G21 задаёт миллиметры, G90 — абсолютные координаты.

`Файл → threshold → бинарная маска → spans → generate → G0 и G1 → decode → preview`

[Отчёт](labs/03-raster/REPORT.md) · [`threshold`](labs/03-raster/raster.py#L55) · [`spans`](labs/03-raster/raster.py#L64) · [`generate`](labs/03-raster/raster.py#L100) · [`decode`](labs/03-raster/raster.py#L130) · [`preview`](labs/03-raster/raster.py#L145)

### ЛР 4. Цвет в кадре и команды ESP32

На ПК работают Python, OpenCV, NumPy и клиент Paho. Для приёмника подготовлен скетч ESP32 DevKitC с PubSubClient. Красный индикатор на GPIO2, зелёный на GPIO4. Схема для платы: Wi-Fi → TCP → MQTT, порт 1883. Serial 115200 выводит доли площадей. Локальный тест использует TCP на 127.0.0.1 и временный порт. Это не проверка радиоканала.

`Кадр BGR → HSV → маски → контуры → messages → брокер → onMessage → setLED → GPIO`

[Отчёт](labs/04-opencv-mqtt/REPORT.md) · [`process`](labs/04-opencv-mqtt/cv_red_mqtt.py#L23) · [`messages`](labs/04-opencv-mqtt/cv_red_mqtt.py#L58) · [`connect`](labs/04-opencv-mqtt/cv_red_mqtt.py#L67) · [`send`](labs/04-opencv-mqtt/cv_red_mqtt.py#L88) · [`run`](labs/04-opencv-mqtt/cv_red_mqtt.py#L118) · [`setLED`](labs/04-opencv-mqtt/wokwi/logic.h#L9)

### ПР 1. Кнопка и частота мигания

MILUINO, К1986ВЕ92QI, ядро Cortex-M3. По схеме PA0 — кнопка с подтяжкой вверх, PA1 — выход на светодиод через резистор. В этой работе нажатию на выводе соответствует ноль. GPIO порта A, опрос раз в 1 мс. Внешнего последовательного обмена нет. Параметр now задаёт время, pressed — уже преобразованный логический признак нажатия.

`PA0 → pressed → raw → выдержка 20 мс → stable → fast → led → PA1`

[Отчёт](practice/01-gpio/REPORT.md) · [`tick`](practice/01-gpio/logic.c#L11)

### ПР 2. Таймеры, ШИМ и входной захват

MILUINO, К1986ВЕ92QI. По схеме PA1 / TMR1_CH1 — светодиод, PE0 / TMR2_CH1 — команда сервоприводу, PC2 / TMR3_CH1 — вход захвата. Расчёт ведётся для тактирования 80 МГц. Каналы таймеров. ШИМ передаёт длительность импульса, входной захват запоминает значение счётчика по фронту. SPI, I²C и UART для этого не требуются.

`80 МГц → делитель 80 → 1 мкс на такт → период и сравнение либо две метки захвата`

[Отчёт](practice/02-timers/REPORT.md) · [`pwm_led`](practice/02-timers/logic.c#L8) · [`pwm_servo`](practice/02-timers/logic.c#L16) · [`capture_hz`](practice/02-timers/logic.c#L25) · [`timer_irq`](practice/02-timers/logic.c#L35)

### ПР 3. АЦП, фильтры и обратная связь

MILUINO, К1986ВЕ92QI. По схеме PD5 / ADC5 получает сигнал от делителя с фотодатчиком. PA1 / TMR1_CH1 управляет яркостью светодиода. В тесте отклик датчика рассчитан. Аналоговый вход АЦП и выход ШИМ. Связь между выходом и входом в задаче оптическая. Каждые 10 мс программа получает новое число от 0 до 4095.

`raw → скользящее среднее и EMA → ошибка reference − ema → duty → модель освещённости → следующий raw`

[Отчёт](practice/03-adc/REPORT.md) · [`sample`](practice/03-adc/logic.c#L10)

### ПР 4. Команды через UART

MILUINO, К1986ВЕ92QI, UART1. На схеме PB5 / TXD идёт к RX адаптера, PB6 / RXD — к TX. Нужен общий провод. Для расчёта принят вход 80 МГц. Асинхронный интерфейс 115200, 8N1: восемь бит данных, без бита чётности, один стоповый бит. Общей тактовой линии нет. USB–UART в опыте заменён вводом тестовых строк.

`Символ → uart_rx_isr → кольцо → poll → строка → command → ответ или изменение LED / PWM`

[Отчёт](practice/04-uart/REPORT.md) · [`uart_rx_isr`](practice/04-uart/logic.c#L11) · [`poll`](practice/04-uart/logic.c#L67) · [`command`](practice/04-uart/logic.c#L35) · [`same`](practice/04-uart/logic.c#L24) · [`init_uart`](practice/04-uart/setup.c#L9)

### ПР 5. Внешнее прерывание и кнопка

MILUINO, К1986ВЕ92QI. На схеме PA0 / EXT_INT1 — вход, PA1 и PA5 — индикаторы, PA3 / TMR1_CH2 — ШИМ. В отличие от ПР 1 кнопка подаёт высокий уровень. GPIO, вход внешнего прерывания IRQ28, контроллер прерываний NVIC и канал таймера. Прерывание — сигнал ядру о событии, а не шина обмена.

`Активный уровень → ext_irq → флаги masked и pending → service → подтверждение → действие после отпускания`

[Отчёт](practice/05-interrupts/REPORT.md) · [`ext_irq`](practice/05-interrupts/logic.c#L12) · [`service`](practice/05-interrupts/logic.c#L21)

### ПР 6. Чтение памяти через SPI

MILUINO, К1986ВЕ92QI. Для опыта выбрана модель EEPROM с 16-битным адресом, а не экран. SSP1 работает как ведущий SPI. PF1 — SCK, PF0 — MOSI, PF3 — MISO, PF2 — CS. SPI, режим 0: CPOL = 0, CPHA = 0. Частота 1 МГц, восемь бит, старший бит первым. Физический CS активен нулём. В программе select(1) означает «выбрать устройство».

`CS активен → 03 → 12 → 34 → FF на MOSI → 3A на MISO → CS снят`

[Отчёт](practice/06-spi/REPORT.md) · [`init_spi`](practice/06-spi/logic.c#L14) · [`read_poll`](practice/06-spi/logic.c#L22) · [`start_read`](practice/06-spi/logic.c#L37) · [`spi_rx_irq`](practice/06-spi/logic.c#L53)

### ПР 7. Термометр TMP102 по I²C

MILUINO, К1986ВЕ92QI и модель TMP102. На схеме PC0 — SCL, PC1 — SDA. Обе линии с подтяжками. При ADD0 на земле семибитный адрес датчика равен 0x48. I²C, 100 кГц. SCL задаёт такты, SDA переносит адрес и данные. Адрес устройства 0x48 и номер регистра 0x00 или 0x02 — разные величины.

`Выбор регистра → повторный START → чтение двух байтов → 12-битный код со знаком → деление на 16`

[Отчёт](practice/07-i2c/REPORT.md) · [`init_i2c`](practice/07-i2c/logic.c#L13) · [`set_low`](practice/07-i2c/logic.c#L20) · [`update_temp`](practice/07-i2c/logic.c#L31)

### ПР 8. Журнал температуры на FAT16

MILUINO, К1986ВЕ92QI. Предполагаемая связь с SD: PF1 — CLK, PF0 — DI, PF3 — DO, PF2 — CS. В выполненном опыте носитель заменён массивом памяти ПК. Проект: SSP1 в режиме SPI, начальная частота до 400 кГц. Реально проверена цепочка FatFs → diskio → память. FAT16 — способ организации файлов, не протокол передачи по проводам.

`SD_Init → SD_WriteLog → f_open → f_write → f_sync → f_close → повторное подключение → SD_ReadLog`

[Отчёт](practice/08-fatfs/REPORT.md) · [`SD_Init`](practice/08-fatfs/logic.c#L7) · [`SD_WriteLog`](practice/08-fatfs/logic.c#L13) · [`SD_ReadLog`](practice/08-fatfs/logic.c#L32) · [`disk_read`](practice/08-fatfs/disk.c#L36) · [`disk_write`](practice/08-fatfs/disk.c#L47)

### ПР OpenCV. Контроль размеров по видео

ПК, Python, OpenCV и NumPy. Для отдельной части с готовыми моделями используются ONNX Runtime, YOLOv8n и MediaPipe. Обязательной платы и подключения камеры нет. Видео записывается и читается как локальный файл MJPG. В этой работе нет MQTT или ESP32. В отличие от ЛР 4 здесь программа не отправляет команды индикаторам.

`frame → видео → process → маска HSV → контуры → площадь и допуск → метка OK или SIZE`

[Отчёт](practice/opencv/REPORT.md) · [`frame`](practice/opencv/vision.py#L53) · [`process`](practice/opencv/vision.py#L75) · [`video`](practice/opencv/vision.py#L108) · [`person`](practice/opencv/vision.py#L159) · [`ml`](practice/opencv/vision.py#L195)

## Восемь заданий на STM32F107

### Задание 1. Тактирование и управление портом

STM32F107VC, Cortex-M3. В этом проекте выбран внутренний генератор HSI 8 МГц, без PLL. В ЛР 1 частота равна 72 МГц, а в расчётах MILUINO приняты 80 МГц. RCC управляет тактированием. AHB связана мостами с APB1 и APB2. Порт GPIOB расположен на APB2. Светодиод PB0 подключается к обычному цифровому выходу.

`configure → параметры частот → pin → GPIOB_CRL → ODR или BSRR → PB0`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`configure`](stm32/cortex-m3/logic.c#L13) · [`led_write`](stm32/cortex-m3/logic.c#L23)

### Задание 2. Светофор с отложенной заявкой

STM32F107VC. В модели регистров кнопка PC13 активна нулём. Четыре бита состояния выводятся на PD2, PD3, PD4 и PD5. GPIOC и GPIOD на APB2, периодический вызов от TIM4 на APB1. Кнопка читается по времени, не через отдельный внешний обработчик.

`PC13 → press → pending → traffic → mask → PD2…PD5`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`elapsed`](stm32/cortex-m3/logic.c#L32) · [`press`](stm32/cortex-m3/logic.c#L41) · [`traffic`](stm32/cortex-m3/logic.c#L62)

### Задание 3. События таймеров и мигание

STM32F107VC. Два таймера получают по 8 МГц: TIM2 отвечает за полусекундные события, TIM4 — за миллисекунды. TIM2 и TIM4 находятся на APB1. Обновления поступают в NVIC. Здесь номер 28 относится к TIM2, а 30 — к TIM4, не к входу кнопки MILUINO.

`Частота таймера → PSC → CNT до ARR → флаг UIF → обработчик → изменение счётчика или вывода`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`timer`](stm32/cortex-m3/probe.c#L35) · [`TIM2_IRQHandler`](stm32/cortex-m3/probe.c#L95) · [`TIM4_IRQHandler`](stm32/cortex-m3/probe.c#L106) · [`state`](stm32/cortex-m3/probe.c#L136)

### Задание 4. Изменение яркости с помощью ШИМ

STM32F107VC. TIM3_CH1 связан с PA6. TIM4 раз в миллисекунду задаёт новый уровень яркости. TIM3 и TIM4 на APB1, порт A на APB2. На выходе формируется ШИМ, без отдельной линии данных или адреса устройства.

`TIM4 → fade или ручная поправка adjust → CCR1 таймера TIM3 → PA6`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`fade`](stm32/cortex-m3/logic.c#L106) · [`adjust`](stm32/cortex-m3/logic.c#L113)

### Задание 5. Сервопривод и шаговый двигатель

STM32F107VC. В модели PA0 — потенциометр, PA8 / TIM1_CH1 — команда сервоприводу. Для шагового привода заданы направление и последовательность событий STEP. TIM1 и АЦП на APB2. Сервосигнал, STEP и DIR — линии управления, а не последовательные шины. Полноценного аппаратного драйвера шагового двигателя в этом коде нет.

`Код АЦП → knob_deg → pulse_us → CCR1; отдельно knob_ms → step_start → step_tick → позиция`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`pulse_us`](stm32/cortex-m3/logic.c#L123) · [`knob_deg`](stm32/cortex-m3/logic.c#L129) · [`knob_ms`](stm32/cortex-m3/logic.c#L135) · [`step_start`](stm32/cortex-m3/logic.c#L145) · [`step_tick`](stm32/cortex-m3/logic.c#L159)

### Задание 6. Перевод показаний АЦП в вольты

STM32F107VC. Аналоговый вход PA0 / ADC1_IN0. Для расчёта принято опорное напряжение 3,3 В, разрядность — 12 бит. ADC1 и GPIOA относятся к APB2. Аналоговое напряжение подаётся прямо на вывод; последовательный датчик на I²C в этом опыте не используется.

`PA0 → признак готовности ADC1 → регистр данных → код 0…4095 → mv и pct`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`mv`](stm32/cortex-m3/logic.c#L173) · [`pct`](stm32/cortex-m3/logic.c#L179)

### Задание 7. ЖК-дисплей 16 × 2

STM32F107VC. В проекте предусмотрены I²C1 на PB6 / SCL и PB7 / SDA и двухстрочный индикатор. Воспроизведено содержимое экрана в памяти. I²C1 на APB1, порт B на APB2. Расчёт для 100 кГц при 8 МГц. Функция show сравнивает символы в массиве; она сама не передаёт их по SDA.

`Код АЦП → mv и pct → digits → две строки по 16 символов → сравнение с прошлым экраном`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`digits`](stm32/cortex-m3/logic.c#L189) · [`show`](stm32/cortex-m3/logic.c#L198)

### Задание 8. Последовательный обмен командами

STM32F107VC. В схеме USART2: PA2 — TX, PA3 — RX. На стороне модели два направления передачи представлены отдельными очередями по 64 байта. USART2 на APB1 в асинхронном режиме 8N1. GPIOA на APB2. Для 8 МГц и заданных 115200 бод расчётное значение BRR = 69.

`send_text → push и pop → receive → decode → шаги при необходимости → reply_to → очередь ответа`

[Отчёт](stm32/cortex-m3/REPORT.md) · [`receive`](stm32/cortex-m3/logic.c#L276) · [`decode`](stm32/cortex-m3/logic.c#L254) · [`number`](stm32/cortex-m3/logic.c#L240) · [`send_text`](stm32/cortex-m3/logic.c#L324) · [`reply_to`](stm32/cortex-m3/logic.c#L337)

## Дополнительные задания

### Вариант 1. Светофор с регулировкой времени

Nucleo-C031C6, STM32C031C6, ядро Cortex-M0+. Среда STM32duino. D2…D6 — пять огней, D7 — кнопка с подтяжкой, D8 — звук, A0 — потенциометр. GPIO, аналоговый вход, интервалы millis() и звуковой сигнал tone(). Обмена SPI или I²C нет. D2 и другие D-обозначения — номера на разъёмах платы, не имена портов STM32.

`Кнопка → pending → окончание STOP → измерение A0 → CROSS → маска огней и звука`

[Отчёт](additional/01-crossing/REPORT.md) · [`span`](additional/01-crossing/logic.h#L11) · [`update`](additional/01-crossing/logic.h#L18)

### Вариант 2. Текст на экране ILI9341

Nucleo-C031C6, STM32C031C6. Контроллер дисплея — ILI9341. Координаты задают A3 и A0. Кнопка D4 меняет цвет и размер текста. CS — D3, D/C — D2. SPI через аппаратный интерфейс платы. SCK задаёт такты, MOSI передаёт команды и данные, CS выбирает дисплей. Отдельная линия D/C различает команды и передаваемые данные.

`Два АЦП и кнопка → Panel::update → frame → стирание старого → draw → дисплей`

[Отчёт](additional/02-display/REPORT.md) · [`update`](additional/02-display/logic.h#L11) · [`draw`](additional/02-display/logic.h#L52) · [`frame`](additional/02-display/logic.h#L62)

### Доп. 3. Каретка с двумя концевиками

В motion.cpp выполнена модель C++ на ПК без привязки к определённому МК. Входы: START, STOP, два концевика, две кнопки ручного хода и положение потенциометра. Заданы сигналы STEP и DIR. Это управляющие линии драйвера двигателя. Модель возвращает направление шага и хранит координату, но не формирует на выводе физический импульс.

`Button::event → Carriage::move → OFF, HOME, BACK, RUN или FAULT → шаг и координата`

[Отчёт](additional/models/REPORT.md) · [`event`](additional/models/motion.cpp#L19) · [`move`](additional/models/motion.cpp#L50)

### Доп. 4. Маркер на LCD 1602

В задании указаны ESP32, две кнопки на GPIO16 и GPIO17 с подтяжкой и символьный дисплей 16 × 2. Расчёт в motion.cpp выполняется на ПК. Для дисплея предусмотрен адаптер I²C с адресом 0x27. В коде экран представлен строкой длиной 16 символов. Передача по SCL и SDA не моделируется.

`Состояние кнопок → Button::event → Cursor::poll → новая позиция → две записи в строку`

[Отчёт](additional/models/REPORT.md) · [`event`](additional/models/motion.cpp#L19) · [`poll`](additional/models/motion.cpp#L132)

### Доп. 5. Движение по точкам на двух осях

Расчёт выполнен в C++ без выбора конкретной платы. По заданию есть экран 240 × 320, входы A0 и A1, кнопки SAVE и PLAY на D4, D5, разрешение на D10. На ось X отведены D6, D7, на ось Y — D8, D9. У каждой оси свои STEP и DIR. Тип интерфейса TFT из расчётного кода не определяется.

`Показания двух ручек → Path::save → точки → Path::play → Path::line → изменения X и Y`

[Отчёт](additional/models/REPORT.md) · [`save`](additional/models/motion.cpp#L160) · [`play`](additional/models/motion.cpp#L210) · [`line`](additional/models/motion.cpp#L177)

### Доп. 7. ПИД-регулятор

Численный эксперимент в Python. Объект первого порядка вычисляется по уравнению, датчик и исполнительное устройство представлены числами. Платы и аппаратного интерфейса нет. Связь между блоками задаётся переменными. SP — требуемая температура, PV — состояние объекта, measurement — измерение с шумом, U — управляющее воздействие.

`Ошибка SP − measurement → P, I, D → ограничение U → новое PV → следующее измерение`

[Отчёт](additional/models/REPORT.md) · [`sim`](additional/models/experiments.py#L22) · [`score`](additional/models/experiments.py#L74) · [`pid`](additional/models/experiments.py#L95)

### Доп. 8. Монитор параметров среды

По заданию Blue Pill: DHT22 на PB0, сигналы дыма и света на PA0 и PA1, кнопка PA2, звук PB1 и индикатор PB12. Дисплей использует PB11, PB10, PA7, PA6, PA5, PA4. Для DHT22 предусмотрена отдельная цифровая линия, для двух аналоговых сигналов — АЦП. Дисплей подключается несколькими линиями GPIO, а не по I²C как в доп. 4. Программа получает уже готовые значения.

`Четыре значения → Monitor.sample → состояние каждого канала → общая тревога → текст, свет и звук`

[Отчёт](additional/models/REPORT.md) · [`__init__`](additional/models/experiments.py#L116) · [`button`](additional/models/experiments.py#L124) · [`sample`](additional/models/experiments.py#L133) · [`monitor`](additional/models/experiments.py#L169)

## Документация

- [Миландр. К1986ВЕ92QI](https://ic.milandr.ru/products/mikrokontrollery_i_protsessory/32_razryadnye_mikrokontrollery/k1986ve92qi/)
- [STMicroelectronics. STM32F107VC](https://www.st.com/en/microcontrollers-microprocessors/stm32f107vc.html)
- [STMicroelectronics. Nucleo-C031C6](https://www.st.com/en/evaluation-tools/nucleo-c031c6.html)
- [Texas Instruments. TMP102](https://www.ti.com/lit/ds/symlink/tmp102.pdf)
- [ChaN. FatFs](https://elm-chan.org/fsw/ff/)
