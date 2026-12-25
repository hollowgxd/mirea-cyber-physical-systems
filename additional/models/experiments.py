"""ПИД и три дисплейных страницы. Измерения в этой работе синтетические."""

import math, csv, statistics
from pathlib import Path

out = Path(__file__).parent / "results"
out.mkdir(exist_ok=True)


# Сохраняет названия столбцов и строки расчёта в CSV. Один файл содержит одну таблицу, чтобы её
# можно было открыть без запуска модели.
def write(name, head, rows):
    with (out / (name + ".csv")).open("w", newline="") as h:
        f = csv.writer(h)
        f.writerow(head)
        f.writerows(rows)


# Моделирует объект и регулятор с шагом 0,1 с. SP — задание, PV — состояние объекта, U —
# ограниченное воздействие. При насыщении разность между допустимым и расчётным U корректирует
# интеграл.
def sim(tau=6, K=0.4, kp=4, ki=1, kd=0.12, noise=0, anti=True, filter_d=True, hard=False):
    dt = 0.1
    pv = 20
    integ = 0
    last = 20
    df = 0
    data = []
    state = 91
    for i in range(1201):
        t = i / 10
        sp = (50 if t < 30 else 24) if hard else (20 if t < 2 else 35)
        state ^= (state << 13) & 0xFFFFFFFF
        state ^= state >> 17
        state ^= (state << 5) & 0xFFFFFFFF
        meas = pv + noise * (state / 0xFFFFFFFF * 2 - 1)
        err = sp - meas
        # Производная взята по измерению со знаком минус, чтобы скачок задания не давал
        # отдельный выброс D.
        rawD = -(meas - last) * kd / dt
        df = (0.75 * df + 0.25 * rawD) if filter_d else rawD
        last = meas
        raw = kp * err + integ + df
        u = max(-100, min(100, raw))
        # Если исполнитель уже на пределе, разность u и raw возвращает интеграл к допустимому
        # диапазону.
        integ += (ki * err + ((u - raw) * 0.9 if anti else 0)) * dt
        if anti:
            integ = max(-100, min(100, integ))
        data.append([t, sp, pv, u, integ, meas])
        pv += dt * (20 + K * u - pv) / tau
        assert math.isfinite(pv) and abs(u) <= 100
    return data


tests = {
    "P": dict(ki=0, kd=0),
    "PI": dict(kd=0),
    "PID": dict(),
    "slow": dict(tau=24),
    "K_025": dict(K=0.25),
    "high_gain": dict(kp=8),
    "noise_PI": dict(kd=0, noise=0.8),
    "noise_D": dict(noise=0.8, filter_d=False),
    "noise_filter": dict(noise=0.8),
    "windup": dict(K=0.2, hard=True, anti=False),
    "backcalc": dict(K=0.2, hard=True),
}


# Считает установившееся значение, максимум, время входа в полосу 2 %, разброс управления и
# максимум модуля интеграла. Время определяется по последнему выходу из полосы, не по первому
# попаданию.
def score(d, at=2):
    vals = [v for v in d if v[0] >= at]
    sp = d[-1][1]
    eps = 0.02 * abs(sp - (20 if at == 2 else 40))
    tail = [v[0] for v in vals if abs(v[2] - sp) > eps]
    settling = (
        round(tail[-1] + 0.1 - at, 1)
        if tail and tail[-1] < 120
        else ("> " + str(120 - at) if tail else "0")
    )
    return [
        round(d[-1][2], 3),
        round(max(v[2] for v in vals), 3),
        settling,
        round(statistics.pstdev([v[3] for v in d[-300:]]), 3),
        round(max(abs(v[4]) for v in vals), 3),
    ]


# Повторяет расчёт для 11 наборов параметров и сохраняет отсчёты и сводку. Сравни варианты с
# шумом и без фильтра производной, затем с ограничением интеграла и без него.
def pid():
    summary = []
    samples = []
    simulations = {}
    for name, args in tests.items():
        d = sim(**args)
        simulations[name] = d
        summary.append([name] + score(d, 30 if args.get("hard") else 2))
        samples.extend([[name] + [round(y, 5) for y in row] for row in d])
    write("pid", ["case", "t", "SP", "PV", "U", "I", "measurement"], samples)
    write("pid_summary", ["case", "last", "maximum", "settling_s", "std_U", "max_abs_I"], summary)
    assert abs(simulations["P"][-1][2] - (20 + 15 * 1.6 / 2.6)) < 1e-4
    assert abs(simulations["PID"][-1][2] - 35) < 0.01
    assert summary[8][4] < summary[7][4]
    assert summary[10][5] <= 100 and summary[9][5] > 100
    print("PID PASS:", len(samples), "points")


class Monitor:
    # Создаёт монитор четырёх величин. Для каждой задаёт нижнюю и верхнюю границы и ширину
    # гистерезиса, а также начальную страницу и состояние звука.
    def __init__(self):
        self.state = [0] * 4
        self.limits = [(5, 35, 0.5), (30, 80, 2), (-math.inf, 1000, 25), (20, 90, 3)]
        self.mute = False
        self.page = 0

    # По длительности нажатия выбирает действие. Меньше 25 мс игнорирует, от 25 до 999 мс
    # листает страницы, начиная с 1000 мс переключает звук.
    def button(self, ms):
        if ms >= 1000:
            self.mute = not self.mute
        elif ms >= 25:
            self.page = (self.page + 1) % 3

    # Классифицирует температуру, влажность, сигнал условного датчика газа и освещённость. При
    # возврате к норме учитывает прошлое состояние. ERR означает пропуск или неверное число, а
    # не превышение порога.
    def sample(self, tmp, rh, mq, lux, ms):
        for i, (v, (low, high, h)) in enumerate(zip((tmp, rh, mq, lux), self.limits)):
            prev = self.state[i]
            if v is None or not math.isfinite(v):
                self.state[i] = 2
            elif v > high or (prev == 1 and v > high - h):
                self.state[i] = 1
            elif v < low or (prev == -1 and v < low + h):
                self.state[i] = -1
            else:
                self.state[i] = 0
        labels = [{0: "-", 1: "!H", -1: "!L", 2: "ERR"}[v] for v in self.state]
        active = any(v in [-1, 1] for v in self.state)
        led = int(active and ms % 1000 < 500)
        sound = int(led and not self.mute)

        # Готовит короткую строку для дисплея: округляет число до одного знака и показывает два
        # дефиса, если измерение отсутствует.
        def fmt(v):
            return "--" if v == None else str(round(v, 1))

        lines = [
            ("T " + fmt(tmp) + " " + labels[0], "H " + fmt(rh) + " " + labels[1]),
            ("S " + str(mq) + " " + labels[2], "L " + fmt(lux) + " " + labels[3]),
            (
                ("ACTIVE" if active else "OK") + (" MUTE" if self.mute else ""),
                ("DHT ERROR" if 2 in self.state else "|" * min(15, int(mq / 100))),
            ),
        ]
        lcd = lines[self.page]
        assert max(map(len, lcd)) <= 16
        return labels + [int(active), led, sound, self.page + 1] + list(lcd)


# Проигрывает десять ситуаций с кнопкой и датчиками, затем подаёт колебания около 35 °C.
# Сравнивает число переключений без обработки, со средним по пяти точкам и с гистерезисом.
def monitor():
    m = Monitor()
    items = []
    cases = [
        (22, 50, 400, 40),
        (35, 80, 1000, 90),
        (36, 82, 1100, 91),
        (34.8, 79, 995, 89),
        (34, 77, 970, 86),
        (4, 29, 400, 10),
        (5, 30, 400, 20),
        (6, 34, 400, 26),
        (None, None, 400, 50),
        (22, 50, 1700, 42),
    ]
    for i, v in enumerate(cases):
        if i in (1, 2, 4, 5, 8, 9):
            m.button(100)
        if i in (3, 5):
            m.button(1200)
        data = m.sample(*v, i * 1000)
        items.append([i] + list(v) + data)
    assert [r[9] for r in items] == [0, 0, 1, 1, 0, 1, 1, 0, 0, 1]
    assert items[3][10] == 1 and items[3][11] == 0 and items[8][5] == "ERR"
    assert m.sample(22, 50, 1700, 42, 9500)[5:7] == [0, 0]
    assert set(r[12] for r in items) == {1, 2, 3}
    write(
        "environment",
        [
            "n",
            "T",
            "RH",
            "MQ_model",
            "L_pct",
            "Tflag",
            "Hflag",
            "Sflag",
            "Lflag",
            "alarm",
            "led",
            "sound",
            "screen",
            "line_1",
            "line_2",
        ],
        items,
    )
    # Отдельная серия для оценки дребезга порога и сглаживания.
    temps = [34.2] * 6 + [35.2, 34.9] * 10 + [34.2] * 6
    m = Monitor()
    traces = []
    for i, v in enumerate(temps):
        avg = statistics.mean(temps[max(0, i - 4) : i + 1])
        alarm = m.sample(v, 50, 440, 50, 1000 * i)[4]
        traces.append([i, v, int(v > 35), int(avg > 35), alarm])
    write("threshold", ["n", "T", "raw", "MA5", "hysteresis"], traces)
    counts = [sum(a[k] != b[k] for a, b in zip(traces, traces[1:])) for k in (2, 3, 4)]
    assert counts[0] > counts[2] and counts[2] == 2
    print("Monitor PASS:", len(items), "cases, transitions raw/MA5/hysteresis:", *counts)


if __name__ == "__main__":
    pid()
    monitor()
