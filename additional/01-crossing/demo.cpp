#include "logic.h"
Junction j;
// Связывает демонстрацию в браузере с тем же автоматом, что используется в скетче. Принимает
// время в миллисекундах, нажатие и положение ручки, возвращает маску выходов.
extern "C" unsigned run(unsigned time, unsigned down, unsigned knob) {
    return j.update(time, down, knob);
}

// Даёт странице прочитать состояние без нового шага автомата: 0 — номер фазы, 1 — ожидающая
// заявка, другое значение — длительность перехода в миллисекундах.
extern "C" unsigned info(unsigned i) {
    return i == 0 ? j.state : i == 1 ? j.pending : j.walk;
}
