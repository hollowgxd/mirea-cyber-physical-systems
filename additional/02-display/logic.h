#pragma once
#include <stdint.h>
// Стандартный шрифт GFX: 6x8, девять знакомест, рамка + поля по 3 px.
struct Panel {
    int x = 0, y = 0, w = 0, h = 0, scale = 3;
    bool drawn = false, raw = false, stable = false, style = false, lastStyle = false;
    uint32_t since = 0, last = 0;
    // Вычисляет координаты рамки из двух показаний АЦП. Сначала вычитает размер рамки из
    // размера экрана, поэтому она не выходит за края. После подавления дребезга меняет стиль и
    // разрешает перерисовку не чаще раза в 50 мс.
    bool update(uint32_t ms, int ax, int ay, bool key) {
        if (raw != key) {
            raw = key;
            since = ms;
        }
        if (raw != stable && uint32_t(ms - since) >= 25) {
            stable = raw;
            if (stable)
                style = !style;
        }
        if (drawn && uint32_t(ms - last) < 50)
            return false;
        // Надпись содержит девять символов по шесть точек. Добавляем по три пикселя поля с
        // обеих сторон.
        int s = style ? 2 : 3, nw = 9 * 6 * s + 6, nh = 8 * s + 6;
        if (ax < 0)
            ax = 0;
        if (ay < 0)
            ay = 0;
        if (ax > 1023)
            ax = 1023;
        if (ay > 1023)
            ay = 1023;
        // При крайнем положении ручки x + ширина рамки будет ровно 320, а не 320 плюс ширина.
        int nx = (320 - nw) * ax / 1023, ny = (240 - nh) * ay / 1023;
        if (drawn && nx == x && ny == y && lastStyle == style)
            return false;
        x = nx;
        y = ny;
        w = nw;
        h = nh;
        scale = s;
        lastStyle = style;
        drawn = true;
        last = ms;
        return true;
    }
};

// Рисует рамку и надпись с отступом три пикселя. Параметр T позволяет передать как дисплей
// ILI9341, так и тестовый массив пикселей с теми же методами.
template <class T> void draw(T &lcd, const Panel &s, uint16_t color) {
    lcd.drawRect(s.x, s.y, s.w, s.h, color);
    lcd.setTextSize(s.scale);
    lcd.setCursor(s.x + 3, s.y + 3);
    lcd.setTextColor(color);
    lcd.print("RTU MIREA");
}

// Сохраняет старое положение. Когда update сообщает об изменении, затирает старую рамку чёрным
// и рисует новую. Если положение и стиль прежние, на дисплей ничего не отправляется.
template <class T> bool frame(T &lcd, Panel &s, uint32_t now, int ax, int ay, bool down) {
    Panel old = s;
    if (!s.update(now, ax, ay, down))
        return false;
    if (old.drawn)
        draw(lcd, old, 0);
    draw(lcd, s, s.lastStyle ? 0xffe0 : 0x07e0);
    return true;
}
