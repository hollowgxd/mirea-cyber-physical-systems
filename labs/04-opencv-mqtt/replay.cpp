#include "wokwi/logic.h"
#include <cassert>
#include <iomanip>
#include <fstream>
#include <iostream>
#include <string>
// Читает сохранённые пакеты по кадрам и подаёт их той же функции setLED, что и скетч. Проверяет
// конечное состояние каждого кадра и отказ на трёх неверных командах без подключения платы.
int main() {
    std::ifstream in("results/packets.txt");
    State state;
    int frame, prev = -1, count = 0, changes = 0;
    std::string topic, payload;
    // Эта локальная функция проверяет оба индикатора после всех пакетов одного кадра, а не
    // после каждого байта.
    auto check = [&](int i) {
        assert(i >= 0 && i < 11);
        assert(state.red == ((i >= 3 && i <= 5) || i == 8));
        assert(state.green == (i >= 4 && i <= 8));
        ++count;
    };
    while (in >> frame >> topic >> payload) {
        if (frame != prev && prev >= 0)
            check(prev);
        assert(topic.rfind("cv/", 0) == 0);
        bool applied = setLED(state, topic.c_str() + 3, (const unsigned char *)payload.c_str(),
                              payload.size());
        assert(applied == (topic == "cv/red" || topic == "cv/green"));
        changes += applied;
        prev = frame;
    }
    check(prev);
    assert(count == 11 && changes == 8);
    assert(!setLED(state, "red", (const unsigned char *)"11", 2));
    assert(!setLED(state, "red", (const unsigned char *)"x", 1));
    assert(!setLED(state, "other", (const unsigned char *)"1", 1));
    assert(!state.red && !state.green);
    std::cout << "PASS: " << count << " frame states, " << changes
              << " LED messages and 3 invalid values.\n";
}
