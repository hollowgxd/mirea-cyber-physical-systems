import unittest, random
from raster import *


class RasterTest(unittest.TestCase):
    # Для каждого из трёх обходов восстанавливает маску из команд и сравнивает байты.
    # Дополнительно проверяет, что длина всех рабочих ходов равна числу чёрных пикселей,
    # умноженному на шаг.
    def verify(self, mask, pitch):
        for style in ("rows", "cols", "snake"):
            code, s = generate(mask, style, pitch)
            check = preview(code, mask.size, pitch)
            self.assertEqual(bytes(threshold(check, 150).tobytes()), mask.tobytes())
            self.assertEqual(s["lines"], 4 + 2 * s["segments"])
            self.assertAlmostEqual(s["working_mm"], mask.histogram()[0] * pitch, places=4)
            self.assertEqual(len(list(decode(code))), s["segments"])

    # Проверяет яркости по обе стороны порога и точно на границе. При инверсии должны поменяться
    # все три результата.
    def test_exact_threshold(self):
        x = Image.new("L", (3, 1))
        x.putdata([127, 128, 129])
        self.assertEqual(list(threshold(x).tobytes()), [0, 0, 255])
        self.assertEqual(list(threshold(x, invert=True).tobytes()), [255, 255, 0])

    # На полностью белом рисунке не должно быть ни одного хода G1. Служебные строки сохраняются.
    def test_empty(self):
        self.verify(Image.new("L", (3, 6), 255), 0.3)

    # Проверяет единственный чёрный пиксель: он даёт отрезок длиной в один шаг, а не нулевую
    # линию.
    def test_point(self):
        self.verify(Image.new("L", (1, 1), 0), 0.01)

    # Проверяет сплошную чёрную область с дробным шагом. Особенно важны последние пиксели каждой
    # строки и столбца.
    def test_solid(self):
        self.verify(Image.new("L", (10, 8), 0), 0.3333)

    # Передаёт недопустимые шаги, порог и тип обхода. Для каждого случая ожидается ValueError, а
    # не файл с неверными координатами.
    def test_bounds(self):
        for v in (0, -1, float("inf"), float("nan"), 6):
            with self.assertRaises(ValueError):
                generate(threshold(example()), "rows", v)
        with self.assertRaises(ValueError):
            threshold(example(), 256)
        with self.assertRaises(ValueError):
            generate(threshold(example()), "other")

    # Создаёт 60 разных масок. Фиксированное начальное число 44 позволяет повторить ту же
    # последовательность при поиске ошибки.
    def test_random(self):
        rnd = random.Random(44)
        for k in range(60):
            w, h = rnd.randint(1, 32), rnd.randint(1, 25)
            m = Image.new("L", (w, h))
            m.putdata([255 * rnd.randrange(2) for _ in range(w * h)])
            self.verify(m, rnd.choice([0.08, 0.125, 0.25, 0.71]))

    # Проверяет рисунок моста с шагом 0,2 мм на пиксель. Так в тест попадают и длинные линии, и
    # одиночные элементы.
    def test_bridge(self):
        self.verify(threshold(example()), 0.2)


if __name__ == "__main__":
    unittest.main()
