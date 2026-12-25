#include "logic.h"
Panel s;
// Передаёт браузерные координаты и кнопку в Panel::update. Результат указывает, нужно ли
// странице обновить рисунок.
extern "C" unsigned run(unsigned t, unsigned ax, unsigned ay, unsigned key) {
    return s.update(t, ax, ay, key);
}

// Читает одно поле без изменения экрана: при индексах 0–3 возвращает X, Y, ширину или высоту,
// иначе — масштаб шрифта.
extern "C" unsigned info(unsigned i) {
    return i == 0 ? s.x : i == 1 ? s.y : i == 2 ? s.w : i == 3 ? s.h : s.scale;
}
