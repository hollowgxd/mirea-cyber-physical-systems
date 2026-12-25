# Программирование киберфизических систем

В таблицах название работы открывает отчёт, имя файла — основной исходный код. В каждой папке есть `RUN.md` с командами для проверки.

[Контроллеры, выводы и интерфейсы](HARDWARE.md) · [Указатель функций с переходами к коду](FUNCTIONS.md)

## Лабораторные работы

| Работа | Отчёт | Код и материалы |
| --- | --- | --- |
| ЛР 1 | [Светофор с кнопкой на STM32F107](labs/01-traffic-light/REPORT.md) | [`main.c`](labs/01-traffic-light/project/Core/Src/main.c) |
| ЛР 2 | [Регулировка яркости по сигналу АЦП](labs/02-adc-pwm/REPORT.md) | [`logic.c`](labs/02-adc-pwm/logic.c) |
| ЛР 3 | [Преобразование изображения в траекторию XY](labs/03-raster/REPORT.md) | [`raster.py`](labs/03-raster/raster.py) |
| ЛР 4 | [Управление индикаторами ESP32 по результатам обработки кадра](labs/04-opencv-mqtt/REPORT.md) | [`cv_red_mqtt.py`](labs/04-opencv-mqtt/cv_red_mqtt.py) |

## Практические работы на MILUINO

Для практических № 1–8 используется К1986ВЕ92QI с ядром Cortex-M3. Частота 80 МГц принята в расчётах таймеров и UART. Номера выводов относятся к схеме конкретной работы.

| Работа | Отчёт | Код и материалы |
| --- | --- | --- |
| ПР 1 | [Кнопка и переключение частоты мигания](practice/01-gpio/REPORT.md) | [`logic.c`](practice/01-gpio/logic.c) |
| ПР 2 | [Таймеры, ШИМ и измерение частоты](practice/02-timers/REPORT.md) | [`logic.c`](practice/02-timers/logic.c) |
| ПР 3 | [Фильтрация показаний АЦП и обратная связь](practice/03-adc/REPORT.md) | [`logic.c`](practice/03-adc/logic.c) |
| ПР 4 | [Приём команд через UART](practice/04-uart/REPORT.md) | [`logic.c`](practice/04-uart/logic.c) |
| ПР 5 | [Внешние прерывания и длительность нажатия](practice/05-interrupts/REPORT.md) | [`logic.c`](practice/05-interrupts/logic.c) |
| ПР 6 | [Чтение EEPROM по SPI](practice/06-spi/REPORT.md) | [`logic.c`](practice/06-spi/logic.c) |
| ПР 7 | [Измерение температуры с TMP102 по I²C](practice/07-i2c/REPORT.md) | [`logic.c`](practice/07-i2c/logic.c) |
| ПР 8 | [Запись журнала на том FAT16](practice/08-fatfs/REPORT.md) | [`logic.c`](practice/08-fatfs/logic.c) |

## Компьютерное зрение и STM32F107

| Работа | Отчёт | Код и материалы |
| --- | --- | --- |
| ПР OpenCV | [Контроль размеров деталей и распознавание объектов](practice/opencv/REPORT.md) | [`vision.py`](practice/opencv/vision.py) |
| Задания 1–8 | [Периферия STM32F107 и обмен между контроллерами](stm32/cortex-m3/REPORT.md) | [`logic.c`](stm32/cortex-m3/logic.c) |

Для STM32F107 используется отдельная серия из восьми заданий: тактирование, GPIO, таймеры, ШИМ, приводы, АЦП, дисплей и USART. В ней расчёты выполнены для HSI 8 МГц.

## Дополнительные задания

| Работа | Отчёт | Код и материалы |
| --- | --- | --- |
| Задание 1 | [Светофор с регулировкой времени перехода](additional/01-crossing/REPORT.md) | [`sketch.ino`](additional/01-crossing/sketch.ino) |
| Задание 2 | [Управление надписью на дисплее ILI9341](additional/02-display/REPORT.md) | [`sketch.ino`](additional/02-display/sketch.ino) |
| Задания 3, 4, 5, 7 и 8 | [Управление движением, индикация и ПИД-регулирование](additional/models/REPORT.md) | [`motion.cpp`](additional/models/motion.cpp) и [`experiments.py`](additional/models/experiments.py) |

Примеры на Nucleo-C031C6 отличаются от одноимённых работ на MILUINO. В папках со светофором и дисплеем есть файл `demo.html`. Его можно скачать и открыть в браузере без установки среды разработки.

## Условия проверки

Логика проверялась на ПК. Для ЛР 2, ПР 1–8 и серии на STM32F107 выполнялись также программы для Cortex-M3 в эмуляторе Unicorn. Входные сигналы задавались тестами. Для ЛР 4 использовался локальный брокер MQTT. Физические платы, измерительные приборы и облачный симулятор в этих проверках не использовались.
