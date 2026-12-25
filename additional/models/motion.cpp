// Независимые цифровые модели: каретка, LCD 1602 и двухосевая траектория.
// Полный запуск: g++ -std=c++17 -O2 -Wall -Wextra motion.cpp -o motion && ./motion
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <cstdio>
#include <utility>
#include <algorithm>
#include <vector>
#include <array>
#include <string>
#include <filesystem>
using namespace std;
struct Button {
    bool raw = false, on = false;
    uint32_t t = 0, born = 0, next = 0;
    // Подтверждает нажатие через 25 мс. Когда разрешён автоповтор, первое повторное событие
    // приходит через 400 мс, затем через 150 мс, а при долгом удержании — через 75 мс.
    bool event(uint32_t now, bool key, bool repeat = false) {
        if (key != raw) {
            raw = key;
            t = now;
        }
        if (on != raw && now - t >= 25) {
            on = raw;
            if (on) {
                born = now;
                next = now + 400;
                return true;
            }
        }
        if (repeat && on && int32_t(now - next) >= 0) {
            next = now + ((now - born > 1000) ? 75 : 150);
            return true;
        }
        return false;
    }
};
struct Carriage {
    enum Phase { OFF, HOME, RUN, BACK, FAULT };
    Phase phase = OFF;
    int direction = -1, position = 0, back = 0, seek = 0;
    bool homed = false;
    uint32_t last = 0;
    unsigned dt = 4000;
    Button start, ml, mr;
    // Возвращает −1, 0 или 1: один шаг влево, пауза или шаг вправо. Сначала ищет нулевую точку,
    // отходит на четыре шага и переходит к движению. Два активных концевика или безуспешный
    // поиск приводят к FAULT.
    int move(uint32_t us, bool left, bool right, bool begin, bool stop, bool minus, bool plus,
             unsigned pot) {
        bool init = start.event(us / 1000, begin);
        ml.event(us / 1000, minus);
        mr.event(us / 1000, plus);
        // В этой модели концевики не должны быть активны одновременно. Движение при этом
        // блокируется.
        if ((left && right) || phase == FAULT) {
            phase = FAULT;
            return 0;
        }
        if (stop) {
            phase = OFF;
            dt = 4000;
            return 0;
        }
        if (phase == OFF) {
            if (!init)
                return 0;
            phase = homed ? RUN : HOME;
            seek = 0;
            last = us;
            dt = 4000;
        }
        if (phase == HOME) {
            direction = -1;
            if (left) {
                homed = true;
                position = 0;
                direction = 1;
                phase = BACK;
                back = 4;
            } else if (seek >= 240) {
                phase = FAULT;
                return 0;
            }
        }
        int dir = direction;
        if (phase == RUN && ml.on != mr.on)
            dir = ml.on ? -1 : 1;
        if (phase == RUN && ml.on && mr.on)
            return 0;
        if ((dir < 0 && left) || (dir > 0 && right)) {
            if (phase == RUN && (ml.on || mr.on))
                return 0;
            direction = -dir;
            dir = direction;
            phase = BACK;
            back = 4;
            dt = 4000;
        }
        unsigned target = 600 + min(pot, 1023u) * 3400 / 1023;
        if (us - last < dt)
            return 0;
        // Интервал плавно приближается к заданному. STOP имеет приоритет.
        last = us;
        if (dt > target)
            dt -= min(80u, dt - target);
        else if (dt < target)
            dt += min(80u, target - dt);
        if (phase == HOME)
            ++seek;
        if (homed) {
            if (position + dir < 0 || position + dir > 120) {
                phase = FAULT;
                return 0;
            }
            position += dir;
        }
        if (phase == BACK && --back == 0)
            phase = RUN;
        return dir;
    }
};
struct Cursor {
    Button left, right;
    int pos = 0, writes = 0;
    bool wrap = false;
    string line = string(16, ' ');
    // После заставки двигает символ # по строке из 16 позиций. При обычном движении меняются
    // только старая и новая ячейки. Флаг wrap определяет, можно ли перейти с одного края на
    // другой.
    bool poll(unsigned ms, bool a, bool b) {
        if (ms < 4000)
            return false; // RTU MIREA / Hello world!
        if (!writes) {
            line[0] = '#';
            writes++;
        }
        bool l = left.event(ms, a, true), r = right.event(ms, b, true);
        if (l == r)
            return false;
        int n = pos + (r ? 1 : -1);
        n = wrap ? (n + 16) % 16 : clamp(n, 0, 15);
        if (pos == n)
            return false;
        line[pos] = ' ';
        line[n] = '#';
        pos = n;
        writes += 2;
        return true;
    }
};
using Pt = pair<int, int>;
struct Path {
    vector<Pt> pts;
    bool en = false;
    int xsteps = 0, ysteps = 0, iterations = 0, diagonal = 0;
    // Масштабирует два кода АЦП до координат 240 × 320 и при необходимости округляет их до
    // узлов сетки. Не добавляет соседние одинаковые точки и не принимает больше 32 точек.
    bool save(int a, int b, bool snap = true) {
        if (pts.size() == 32)
            return false;
        int x = clamp(a, 0, 1023) * 239 / 1023, y = clamp(b, 0, 1023) * 319 / 1023;
        if (snap) {
            x = min(239, 8 * ((x + 4) / 8));
            y = min(319, 8 * ((y + 4) / 8));
        }
        if (!pts.empty() && pts.back() == Pt(x, y))
            return false;
        pts.emplace_back(x, y);
        return true;
    }

    // Строит отрезок методом Брезенхема. На каждом шаге сравнивает удвоенную накопленную ошибку
    // с порогами, поэтому иногда меняются обе координаты. Число итераций равно большему из двух
    // приращений.
    void line(Pt p, Pt q, FILE *out, int reverse) {
        auto [x, y] = p;
        auto [u, v] = q;
        int dx = abs(u - x), dy = abs(v - y), sx = u > x ? 1 : -1, sy = v > y ? 1 : -1, e = dx - dy;
        int count = 0, x0 = xsteps, y0 = ysteps;
        while (x != u || y != v) {
            int d = e * 2, stepX = 0, stepY = 0;
            // Это два независимых условия, а не выбор одного из двух. Диагонали требуют шага по
            // обеим осям.
            if (d > -dy) {
                e -= dy;
                x += sx;
                ++xsteps;
                stepX = sx;
            }
            if (d < dx) {
                e += dx;
                y += sy;
                ++ysteps;
                stepY = sy;
            }
            ++iterations;
            ++count;
            diagonal += stepX && stepY;
            assert(x >= 0 && x < 240 && y >= 0 && y < 320);
            if (out)
                fprintf(out, "%d,%d,%d,%d,%d,%d\n", iterations, x, y, stepX, stepY, reverse);
        }
        assert(count == max(dx, dy) && xsteps - x0 == dx && ysteps - y0 == dy);
    }

    // Проходит по сохранённым точкам в прямом или обратном порядке. Флаг en установлен только
    // на время воспроизведения. Если точек меньше двух, рисовать отрезок нельзя.
    void play(FILE *out, bool reverse) {
        if (pts.size() < 2)
            return;
        en = true;
        if (reverse)
            for (size_t i = pts.size() - 1; i; i--)
                line(pts[i], pts[i - 1], out, 1);
        else
            for (size_t i = 1; i < pts.size(); i++)
                line(pts[i - 1], pts[i], out, 0);
        en = false;
    }
};

// Моделирует ось с концевиками и остановкой, курсор дисплея и путь по двум осям. Сверяет
// координаты, число записей и обратный маршрут. В каталог results записываются CSV для
// проверки.
int main() {
    filesystem::create_directories("results");
    FILE *f = fopen("results/carriage.csv", "w");
    assert(f);
    fputs("us,position,state,direction,period_us,step\n", f);
    Carriage c;
    int x = 35, lo = 0, hi = 0, jog = 0, parked = -1;
    for (unsigned t = 0; t <= 1000000; t += 100) {
        bool stop = t >= 810000;
        int step = c.move(t, x == 0, x == 120, t < 80000, stop, false, t >= 438000 && t < 520000,
                          t < 450000 ? 0 : 450);
        if (!x && step == 1)
            lo++;
        if (x == 120 && step == -1)
            hi++;
        x += step;
        assert(c.phase != Carriage::FAULT && x >= 0 && x <= 120);
        if (c.homed)
            assert(c.position == x);
        if (stop) {
            assert(step == 0);
            if (parked < 0)
                parked = x;
            assert(parked == x);
        }
        if (c.mr.on && c.phase == Carriage::RUN && step > 0)
            ++jog;
        if (step || t % 10000 == 0)
            fprintf(f, "%u,%d,%d,%d,%u,%d\n", t, x, int(c.phase), c.direction, c.dt, step);
    }
    fclose(f);
    assert(hi && lo && jog && c.homed);
    printf("Axis: left departures=%d right departures=%d jog=%d stop=%d PASS\n", lo, hi, jog,
           parked);
    Carriage stuck;
    assert(!stuck.move(0, true, true, true, false, false, false, 0) &&
           stuck.phase == Carriage::FAULT);
    Carriage lost;
    for (unsigned t = 0; t < 1200000; t += 1000)
        lost.move(t, false, false, true, false, false, false, 1023);
    assert(lost.phase == Carriage::FAULT);
    f = fopen("results/cursor.csv", "w");
    assert(f);
    fputs("ms,x,writes,view\n", f);
    Cursor cur;
    int shifts = 0;
    for (unsigned t = 0; t <= 7400; t++) {
        bool changed =
            cur.poll(t, t >= 6900 && t < 7040, (t >= 4020 && t < 4028) || (t >= 4050 && t < 6800));
        if (t == 4074)
            assert(cur.pos == 0);
        if (t == 4075)
            assert(cur.pos == 1);
        if (t == 6800)
            assert(cur.pos == 15);
        if (changed || t == 4000) {
            fprintf(f, "%u,%d,%d,%s\n", t, cur.pos, cur.writes, cur.line.c_str());
            shifts += changed;
        }
        if (t >= 4000)
            assert(count(cur.line.begin(), cur.line.end(), '#') == 1);
    }
    assert(cur.pos == 14 && cur.writes == 1 + 2 * shifts);
    printf("LCD: moves=%d writes=%d pos=%d PASS\n", shifts, cur.writes, cur.pos);
    fclose(f);
    Cursor loop;
    loop.wrap = true;
    for (int t = 4000; t <= 4030; t++)
        loop.poll(t, true, false);
    assert(loop.pos == 15);
    Path line;
    for (int x = 0; x < 240; x += 7)
        for (int y = 0; y < 320; y += 9)
            line.line({120, 160}, {x, y}, nullptr, 0);
    f = fopen("results/plotter.csv", "w");
    assert(f);
    fputs("tick,x,y,dx,dy,reverse\n", f);
    Path p;
    for (auto pt :
         array<Pt, 6>{{{80, 780}, {155, 425}, {533, 161}, {872, 410}, {950, 802}, {80, 780}}})
        assert(p.save(pt.first, pt.second));
    assert(!p.save(80, 780));
    fprintf(f, "0,%d,%d,0,0,0\n", p.pts.front().first, p.pts.front().second);
    p.play(f, false);
    assert(!p.en);
    const int nx = p.xsteps, ny = p.ysteps, count = p.iterations, both = p.diagonal;
    printf("Path: points=%zu iterations=%d x=%d y=%d both=%d PASS\n", p.pts.size(), count, nx, ny,
           both);
    p.play(f, true);
    assert(!p.en && p.xsteps == 2 * nx && p.ysteps == 2 * ny && p.iterations == count * 2);
    fclose(f);
    Path full;
    for (int j = 0; j < 32; j++)
        assert(full.save(25 * j, 0, false));
    assert(!full.save(970, 0));
    full.pts.clear();
    assert(full.save(970, 0));
    puts(
        "PASS: limits, simultaneous switches, homing timeout, wrap, 1260 segments, reverse, capacity");
}
