# ПР 4. Запуск на ПК

[Отчёт](REPORT.md) · [Все работы](../../README.md)

Команды выполняются из папки этой работы. В [test.c](test.c) задаются входные данные и проверяются результаты.

```bash
gcc -std=c11 -O2 -Wall -Wextra -Werror test.c -o check -lm
./check
gcc -std=c11 -O2 -Wall -Wextra -Werror -DHOST_TEST setup.c -o config
./config
```

## Запуск в эмуляторе

Для сборки нужны Clang с целевой архитектурой ARM и компоновщик ld.lld. Если они не находятся через PATH, укажите пути в переменных CLANG и LLD. Скрипт загружает код Thumb в Unicorn, начинает с `main` и выполняет проверки `assert`. Вывод `printf` в этой сборке отключён.

```bash
python -m pip install unicorn==2.1.4 pyelftools==0.33
python armrun.py
```

Конфигурация проверяется отдельно в [setup.c](setup.c). Для разбора команд адаптер USB–UART не требуется.

## Журналы

- [arm.txt](results/arm.txt)
- [check.txt](results/check.txt)
- [config.txt](results/config.txt)
- [emulated.txt](results/emulated.txt)
- [run.txt](results/run.txt)
