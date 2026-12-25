# ПР 8. Запуск на ПК

[Отчёт](REPORT.md) · [Все работы](../../README.md)

Команды выполняются из папки этой работы. В [test.c](test.c) задаются входные данные и проверяются результаты.

Нужны GCC и Python 3.12. Используйте новое имя образа: программа не заменяет существующий файл. Для пробной записи используется память процесса, доступ к системным дискам не нужен.

```bash
python -m pip install pyfatfs 'setuptools<81'
gcc -std=c11 -O2 -Wall -Wextra -Werror -Ifatfs test.c fatfs/ff.c disk.c -o check
./check card.img
python check_image.py card.img
```

## Запуск в эмуляторе

Для сборки нужны Clang с целевой архитектурой ARM и компоновщик ld.lld. Если они не находятся через PATH, укажите пути в переменных CLANG и LLD. Скрипт загружает код Thumb в Unicorn, начинает с `main` и выполняет проверки `assert`. Вывод `printf` в этой сборке отключён.

```bash
python -m pip install unicorn==2.1.4 pyelftools==0.33
python armrun.py
```

Для [test_arm.c](test_arm.c) в адресном пространстве эмулятора выделено 16 МиБ отдельно от ОЗУ микроконтроллера. Лицензия FatFs R0.16 сохранена в начале [ff.c](fatfs/ff.c).

## Журналы

- [check.txt](results/check.txt)
- [emulated.txt](results/emulated.txt)
- [pc-check.txt](results/pc-check.txt)
- [run.txt](results/run.txt)
