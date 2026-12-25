#include <cassert>
#include <cstdio>
#include <cstring>
#include "logic.h"
// Тестовый растровый приёмник. Маска 5x7 задаёт собственные глифы для проверки очистки.
struct Surface {
    uint16_t a[240][320] = {};
    int px = 0, py = 0, scale = 0;
    uint16_t color = 0;
    // Запоминает в пикселях левый верхний угол следующего символа. Меняет позицию, но ещё не
    // рисует.
    void setCursor(int x, int y) {
        px = x;
        py = y;
    }

    // Задаёт целый множитель размера символа. При масштабе 2 каждая точка образца займёт
    // квадрат 2 × 2.
    void setTextSize(int s) {
        scale = s;
    }

    // Запоминает цвет следующей надписи. Нулевой цвет нужен для стирания предыдущего текста на
    // чёрном фоне.
    void setTextColor(uint16_t c) {
        color = c;
    }

    // Проверяет границы и записывает цвет одного пикселя. В массиве первым идёт номер строки y,
    // затем столбца x.
    void dot(int x, int y, uint16_t c) {
        assert(x >= 0 && y >= 0 && x < 320 && y < 240);
        a[y][x] = c;
    }

    // Рисует верхнюю и нижнюю стороны прямоугольника, затем боковые без повторной обработки
    // углов. Последний столбец имеет координату x + w − 1.
    void drawRect(int x, int y, int w, int h, uint16_t c) {
        for (int i = 0; i < w; i++) {
            dot(x + i, y, c);
            dot(x + i, y + h - 1, c);
        }
        for (int i = 1; i < h - 1; i++) {
            dot(x, y + i, c);
            dot(x + w - 1, y + i, c);
        }
    }

    // Находит для каждого символа маску размером 5 × 7 точек, проверяет биты и наносит
    // увеличенные точки. После символа сдвигает курсор на шесть единиц с учётом масштаба.
    void print(const char *s) {
        static const char *names = "RTU MIEA";
        static const int rows[][7] = {{30, 17, 17, 30, 20, 18, 17}, {31, 4, 4, 4, 4, 4, 4},
                                      {17, 17, 17, 17, 17, 17, 14}, {0, 0, 0, 0, 0, 0, 0},
                                      {17, 27, 21, 21, 17, 17, 17}, {31, 4, 4, 4, 4, 4, 31},
                                      {31, 16, 16, 30, 16, 16, 31}, {14, 17, 17, 31, 17, 17, 17}};
        while (*s) {
            const char *k = strchr(names, *s++);
            assert(k);
            for (int y = 0; y < 7 * scale; y++)
                for (int x = 0; x < 5 * scale; x++)
                    if (rows[k - names][y / scale] & (16 >> (x / scale)))
                        dot(px + x, py + y, color);
            px += 6 * scale;
        }
    }
};

// Сравнивает все пиксели после каждого перемещения со свежим рисунком на пустом экране. Затем
// проверяет пропуск лишних обновлений и границы для обоих размеров шрифта.
int main() {
    Panel s;
    Surface lcd;
    puts("ms,x,y,w,h,scale");
    int count = 0;
    for (unsigned t = 0; t < 1000; t++) {
        int ax = t * 1023 / 950, ay = 1023 - ax;
        bool key = (t >= 223 && t < 230) || (t >= 235 && t < 384);
        if (frame(lcd, s, t, ax, ay, key)) {
            assert(t % 50 == 0 && s.w + s.x <= 320 && s.h + s.y <= 240);
            assert(s.scale == (t < 300 ? 3 : 2));
            Surface expected;
            draw(expected, s, s.lastStyle ? 0xffe0 : 0x07e0);
            assert(memcmp(expected.a, lcd.a, sizeof(lcd.a)) == 0);
            if (count == 0 || count == 10 || count == 19) {
                char name[64];
                snprintf(name, sizeof(name), "frame_%02d.raw", count);
                FILE *f = fopen(name, "wb");
                assert(f);
                assert(fwrite(lcd.a, 1, sizeof(lcd.a), f) == sizeof(lcd.a));
                fclose(f);
            }
            printf("%u,%d,%d,%d,%d,%d\n", t, s.x, s.y, s.w, s.h, s.scale);
            count++;
        }
    }
    assert(count == 20 && s.x + s.w == 320 && s.y == 0);
    for (unsigned t = 1000; t < 1500; t++)
        assert(!frame(lcd, s, t, 1023, 0, false));
    for (int scale = 0; scale < 2; scale++) {
        Panel q;
        q.style = scale;
        for (int i = 0; i <= 1023; i++)
            for (int j = 0; j <= 1023; j++) {
                q.drawn = false;
                assert(q.update(0, i, j, false));
                assert(q.x >= 0 && q.y >= 0 && q.x + q.w <= 320 && q.y + q.h <= 240);
            }
    }
    fprintf(
        stderr,
        "PASS: 2097152 coordinate pairs; 20 frames/second; 500 unchanged samples; pixel comparison 20/20\n");
}
