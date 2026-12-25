# Задание 2. Запуск на ПК

[Отчёт](REPORT.md) · [Все работы](../../README.md)

Сохраните [demo.html](demo.html) на компьютер и откройте в браузере. Внутри находится WebAssembly-модуль с тем же алгоритмом, что в [logic.h](logic.h). Сервер не требуется.

## Тест на C++

```bash
g++ -std=c++17 -O2 -Wall -Wextra test.cpp -o check
./check
```

Тест выводит три кадра в формате RGB565. Изображения для просмотра расположены в папке results.

## Пересборка демонстрации

```bash
clang++ --target=wasm32 -Os -ffreestanding -fno-exceptions -fno-rtti -nostdlib -c demo.cpp -o demo.o
wasm-ld --no-entry --export=run --export=info demo.o -o demo.wasm
```

После изменения алгоритма замените в demo.html данные внутри atob на содержимое нового demo.wasm, закодированное в Base64.

Для платы Nucleo-C031C6 в проект STM32duino переносятся [sketch.ino](sketch.ino) и [logic.h](logic.h). Список библиотек: [libraries.txt](libraries.txt). Сборка для физической платы не проверялась.
