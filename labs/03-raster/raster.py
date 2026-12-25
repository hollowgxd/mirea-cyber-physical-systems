"""Бинаризация, генерация и обратная отрисовка траектории. Без управления станком."""

from pathlib import Path
from math import hypot, isfinite
import argparse
from PIL import Image, ImageDraw, ImageOps


# Рисует небольшой мост в памяти. Это один и тот же исходный рисунок для сравнения порогов и
# способов обхода, поэтому не нужен внешний файл.
def example():
    # Собственный тестовый растр: мост, опоры и отражение в воде.
    im = Image.new("RGB", (180, 114), "#f8f6ec")
    p = ImageDraw.Draw(im)
    p.ellipse((118, 6, 150, 38), fill="#eda752")
    p.line([(11, 66), (169, 66)], fill="#243847", width=6)
    for x in (38, 142):
        p.rectangle((x - 3, 26, x + 3, 88), fill="#243847")
        p.polygon([(x - 7, 29), (x, 16), (x + 7, 29)], fill="#087771")
    for x0, x1, y0, y1 in [
        (8, 38, 64, 28),
        (38, 90, 28, 51),
        (90, 142, 51, 28),
        (142, 172, 28, 64),
    ]:
        points = []
        for x in range(x0, x1 + 1):
            t = (x - x0) / (x1 - x0)
            y = round((1 - t) * y0 + t * y1 + 8 * t * (1 - t))
            points.append((x, y))
            if x % 10 == 0:
                p.line((x, y, x, 64), fill="#36627e", width=1)
        p.line(points, fill="#143b52", width=3)
    for y, off in [(86, 0), (93, 13), (100, -4)]:
        for x in range(10, 155, 34):
            p.line((x + off, y, x + off + 18, y), fill="#588e9b", width=2)
    return im


# Читает изображение, учитывает поворот камеры и заменяет прозрачность белым фоном. После
# уменьшения до 720 × 480 или меньше размеры траектории считают по новому растру.
def load(file):
    with Image.open(file) as s:
        if s.width * s.height > 20_000_000:
            raise ValueError("Изображение слишком велико")
        s = ImageOps.exif_transpose(s).convert("RGBA")
        out = Image.new("RGB", s.size, "white")
        out.paste(s, mask=s.getchannel("A"))
        out.thumbnail((720, 480))
        return out


# Делит пиксели на чёрные и белые по яркости. При пороге 128 значения 127 и 128 чёрные, а 129
# белое. Флаг invert меняет классы местами.
def threshold(im, t=128, invert=False):
    if not 0 <= t <= 255:
        raise ValueError("Порог: 0…255")
    # Чёрный пиксель включается и при равенстве порогу.
    return im.convert("L").point([0 if ((v <= t) != invert) else 255 for v in range(256)])


# Находит подряд идущие чёрные пиксели и отдаёт концы отрезков в пикселях. В «змейке» каждая
# вторая строка идёт справа налево. Координата Y отсчитывается от низа, а не от верха рисунка.
def spans(mask, style):
    if style not in ("rows", "cols", "snake"):
        raise ValueError("Стиль")
    w, h = mask.size
    pix = mask.load()
    vertical = style == "cols"
    for j in range(w if vertical else h):
        size = h if vertical else w
        a = None
        backwards = style == "snake" and j % 2 == 1
        # Лишний шаг после последнего пикселя завершает серию, даже если строка кончилась
        # чёрным.
        for k in range(size + 1):
            i = size - 1 - k if backwards else k
            dark = k < size and (pix[j, i] if vertical else pix[i, j]) == 0
            if dark:
                if a is None:
                    a = i
                b = i
            elif a is not None:
                # Полная ширина серии, в том числе у одиночной точки.
                # Серия с индексами 3, 4, 5 занимает отрезок от 3 до 6. Поэтому правая граница —
                # максимум плюс один.
                lo = min(a, b)
                hi = max(a, b) + 1
                if vertical:
                    yield (j + 0.5, h - lo, j + 0.5, h - hi)
                elif backwards:
                    yield (hi, h - j - 0.5, lo, h - j - 0.5)
                else:
                    yield (lo, h - j - 0.5, hi, h - j - 0.5)
                a = None


# Переводит отрезки в миллиметры с шагом pitch, ставит G0 до начала отрезка и G1 вдоль него.
# Считает длины отдельно. Это плоский эскиз: команд для оси Z и включения инструмента здесь нет.
def generate(mask, style="snake", pitch=0.2, feed=300):
    if not isfinite(pitch) or not 0.01 <= pitch <= 5:
        raise ValueError("Шаг: 0,01…5 мм")
    if not isfinite(feed) or not 1 <= feed <= 10000:
        raise ValueError("Подача: 1…10000")
    lines = ["(XY PREVIEW ONLY - no spindle/laser or Z commands)", "G21", "G90"]
    x = y = cut = rapid = 0.0
    count = 0
    for segment in spans(mask, style):
        x1, y1, x2, y2 = [round(v * pitch, 5) for v in segment]
        # До начала следующего штриха инструмент идёт вхолостую. Рабочая длина считается между
        # концами штриха.
        rapid += hypot(x1 - x, y1 - y)
        cut += hypot(x2 - x1, y2 - y1)
        lines.extend([f"G0 X{x1:.5f} Y{y1:.5f}", f"G1 X{x2:.5f} Y{y2:.5f} F{feed:g}"])
        x, y = x2, y2
        count += 1
    lines.append("M2")
    txt = "\n".join(lines) + "\n"
    return txt, dict(
        segments=count,
        working_mm=round(cut, 4),
        rapid_mm=round(rapid, 4),
        lines=len(lines),
        bytes=len(txt.encode()),
    )


# Читает только формат строк, созданный generate. G0 запоминает позицию, G1 выдаёт отрезок от
# предыдущей точки до новой. Это не универсальный интерпретатор G-кода.
def decode(code):
    pos = None
    for s in code.splitlines():
        p = s.split()
        if p and p[0] in ("G0", "G1"):
            xy = (float(p[1][1:]), float(p[2][1:]))
            if p[0] == "G1":
                if pos is None:
                    raise ValueError("Нет начальной позиции")
                yield *pos, *xy
            pos = xy


# Восстанавливает растр по рабочим отрезкам. Обратный пересчёт через pitch и переворот Y
# позволяют заметить смещение на один пиксель или потерю последней точки.
def preview(code, size, pitch):
    w, h = size
    im = Image.new("RGB", size, "white")
    for a, b, c, d in decode(code):
        x, y, u, v = (round(j / pitch, 3) for j in (a, b, c, d))
        if abs(y - v) < 0.001:
            for i in range(round(min(x, u)), round(max(x, u))):
                im.putpixel((i, h - 1 - int(y)), (183, 54, 32))
        else:
            for i in range(round(min(y, v)), round(max(y, v))):
                im.putpixel((int(x), h - 1 - i), (183, 54, 32))
    return im


# Создаёт окно с тремя видами: исходник, маска и восстановленные ходы. Настройки хранятся в
# переменных Tk, а изображение и результат — в buf, доступном вложенным обработчикам.
def gui(initial=None, capture=None):
    import tkinter as tk
    from tkinter import ttk, filedialog, messagebox
    from PIL import ImageTk

    root = tk.Tk()
    root.title("Растр и траектория")
    root.geometry("1110x590")
    root.configure(background="#e6ecef")
    style = ttk.Style(root)
    style.theme_use("clam")
    style.configure(".", font=("DejaVu Sans", 11))
    style.configure("TButton", padding=7)
    buf = {"im": initial if initial is not None else example()}
    tt = tk.IntVar(value=128)
    pitch = tk.StringVar(value="0.2")
    speed = tk.StringVar(value="300")
    invert = tk.BooleanVar(value=False)
    mode = tk.StringVar(value="Змейка")
    key = {"Строки": "rows", "Столбцы": "cols", "Змейка": "snake"}
    top = tk.Frame(root, bg="#153849", padx=20, pady=14)
    top.pack(fill="x")
    tk.Label(
        top,
        text="Растр   /   Предпросмотр XY",
        font=("DejaVu Sans", 18, "bold"),
        bg="#153849",
        fg="white",
    ).pack(side="left")
    tk.Label(
        top, text="БЕЗ ПОДКЛЮЧЕНИЯ К СТАНКУ", font=("DejaVu Sans", 10), fg="#acdad5", bg="#153849"
    ).pack(side="right")
    options = tk.Frame(root, bg="#e6ecef")
    options.pack(fill="x", padx=16, pady=13)

    # Считывает порог, шаг и подачу, заново строит маску и маршрут, обновляет картинки и длины.
    # При ошибке удаляет старый текст из буфера, чтобы не сохранить чужие параметры.
    def refresh(*a):
        try:
            t = tt.get()
            p = round(float(pitch.get().replace(",", ".")), 4)
            f = float(speed.get())
            m = threshold(buf["im"], t, invert.get())
            code, stats = generate(m, key[mode.get()], p, f)
            right = preview(code, m.size, p)
            buf["code"] = code
            info.configure(
                text=f"Порог: {t}   •   {m.width} × {m.height} px   •   {m.width * p:.2f} × {m.height * p:.2f} мм"
            )
            for lab, content in zip(labs, (buf["im"], m, right)):
                im = ImageOps.contain(content, (334, 257), Image.Resampling.NEAREST)
                lab.image = ImageTk.PhotoImage(im)
                lab.configure(image=lab.image)
            result.configure(
                text="Серий: {segments}          Рабочий ход: {working_mm:.2f} мм          Холостой ход: {rapid_mm:.2f} мм          Строк: {lines}".format(
                    **stats
                )
            )
        except (ValueError, tk.TclError, OverflowError) as e:
            result.configure(text="Проверьте параметры: " + str(e))
            buf["code"] = ""

    # Открывает диалог выбора изображения. При отмене оставляет текущее изображение, а после
    # удачной загрузки запускает пересчёт.
    def op():
        a = filedialog.askopenfilename(
            filetypes=[("Изображения", "*.jpg *.jpeg *.png *.bmp *.webp")]
        )
        if not a:
            return
        try:
            buf["im"] = load(a)
            refresh()
        except Exception as e:
            messagebox.showerror("Чтение", str(e))

    # Пересчитывает маршрут перед записью. Если параметры корректны и выбрано имя, сохраняет
    # команды в текстовый файл, никуда их не отправляя.
    def out():
        refresh()
        if not buf.get("code"):
            return
        file = filedialog.asksaveasfilename(
            defaultextension=".txt", initialfile="траектория.gcode.txt"
        )
        if file:
            Path(file).write_text(buf["code"], encoding="utf-8")

    ttk.Button(options, text="Открыть файл", command=op).pack(side="left", padx=5)
    tk.Scale(
        options,
        from_=0,
        to=255,
        variable=tt,
        orient="horizontal",
        bg="#e6ecef",
        resolution=1,
        command=refresh,
        highlightthickness=0,
        length=172,
    ).pack(side="left", padx=8)
    ttk.Checkbutton(options, text="Инверсия", variable=invert, command=refresh).pack(
        side="left", padx=6
    )
    for s, v in [("мм/px", pitch), ("мм/мин", speed)]:
        tk.Label(options, text=s, bg="#e6ecef").pack(side="left", padx=5)
        entry = ttk.Entry(options, width=6, textvariable=v)
        entry.pack(side="left")
        entry.bind("<Return>", refresh)
        entry.bind("<FocusOut>", refresh)
    cb = ttk.Combobox(options, textvariable=mode, state="readonly", values=list(key), width=10)
    cb.pack(side="left", padx=12)
    cb.bind("<<ComboboxSelected>>", refresh)
    ttk.Button(options, text="Сохранить G-код", command=out).pack(side="right", padx=5)
    info = tk.Label(root, bg="#e6ecef", fg="#245064", font=("DejaVu Sans", 12))
    info.pack(anchor="w", padx=22)
    panels = tk.Frame(root, bg="#e6ecef")
    panels.pack(fill="both", expand=True, padx=12, pady=12)
    labs = []
    for j, s in enumerate(["Исходное изображение", "Бинарная маска", "Рабочие ходы G1"]):
        box = tk.Frame(panels, bg="white", padx=7, pady=8)
        box.pack(fill="both", expand=True, side="left", padx=5)
        tk.Label(box, text=s, bg="white", fg="#153849", font=("DejaVu Sans", 12, "bold")).pack()
        lab = tk.Label(box, bg="white")
        lab.pack(expand=True)
        labs.append(lab)
    result = tk.Label(root, bg="#15665e", fg="white", font=("DejaVu Sans", 12, "bold"), pady=14)
    result.pack(fill="x")
    refresh()
    if capture:

        # Делает снимок уже отрисованного окна по его идентификатору и закрывает окно. Этот
        # обработчик нужен только при запуске с параметром capture.
        def shot():
            import subprocess

            subprocess.run(["import", "-window", str(root.winfo_id()), str(capture)], check=True)
            root.destroy()

        root.after(550, shot)
    root.mainloop()


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("file", nargs="?")
    ap.add_argument("--out")
    ap.add_argument("--pitch", type=float, default=0.2)
    ap.add_argument("--feed", type=float, default=300)
    ap.add_argument("--style", choices=["rows", "cols", "snake"], default="snake")
    ap.add_argument("--threshold", type=int, default=128)
    ap.add_argument("--invert", action="store_true")
    ap.add_argument("--capture")
    o = ap.parse_args()
    im = load(o.file) if o.file else example()
    if not o.out:
        gui(im, o.capture)
    else:
        mask = threshold(im, o.threshold, o.invert)
        code, stat = generate(mask, o.style, o.pitch, o.feed)
        Path(o.out).write_text(code)
        print(stat)
