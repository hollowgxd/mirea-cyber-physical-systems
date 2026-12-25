#pragma once
#include <string.h>
struct State {
    bool red = false, green = false;
};

// Меняет один флаг структуры State только для тем red или green и одного байта «0» или «1».
// Сначала проверяется длина: массив MQTT может не заканчиваться нулём.
inline bool setLED(State &s, const char *topic, const unsigned char *b, unsigned n) {
    if (n != 1 || (b[0] != '0' && b[0] != '1'))
        return false;
    if (strcmp(topic, "red") == 0)
        s.red = (b[0] == '1');
    else if (strcmp(topic, "green") == 0)
        s.green = (b[0] == '1');
    else
        return false;
    return true;
}
