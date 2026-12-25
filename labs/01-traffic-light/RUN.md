# ЛР 1. Запуск на ПК

[Отчёт](REPORT.md) · [Все работы](../../README.md)

Запустите из каталога работы:

```bash
sh tests/run-host-tests.sh
```

Ожидаемая строка: `traffic light state sequence: ok`. Тест подменяет HAL, передаёт программе модельное время и проверяет фактические состояния выходов.

Настройки для STM32CubeIDE находятся в [TrafficLight.ioc](project/TrafficLight.ioc). Для сборки под плату нужен пакет STM32CubeF1. Открывать проект лучше из пути без кириллицы. Сверьте HSE 8 МГц, PLL ×9, APB1 /2, APB2 /1 и режим Serial Wire. Перед повторным созданием файлов HAL сохраните изменения в `USER CODE`.

Схема для Wokwi рассчитана на другую плату. Подробнее: [отличия Blue Pill](simulation/wokwi/README.md).
