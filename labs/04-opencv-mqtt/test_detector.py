import unittest
from cv_red_mqtt import *


class Check(unittest.TestCase):
    # Собирает одноцветный кадр с заданным оттенком, насыщенностью и яркостью. Переводит его в
    # BGR, поскольку именно в таком виде детектор получает изображение.
    def color(self, h, s=240, v=225):
        hsv = np.full((64, 64, 3), (h, s, v), np.uint8)
        return cv.cvtColor(hsv, cv.COLOR_HSV2BGR)

    # Проверяет красный по обе стороны границы шкалы H: около 0 и около 179. Один диапазон
    # inRange пропустил бы часть оттенков.
    def test_wrap(self):
        for h in (0, 5, 175, 179):
            self.assertTrue(Detector().process(self.color(h))[0]["red"]["led"])

    # Проверяет, что зелёный кадр включает только зелёный канал. Состояние красного
    # контролируется отдельно.
    def test_green(self):
        d = Detector().process(self.color(63))[0]
        self.assertTrue(d["green"]["led"])
        self.assertFalse(d["red"]["led"])

    # Передаёт серый, слишком тёмный и синий кадры. Ни один из них не должен считаться красным.
    def test_neutral(self):
        for frame in (self.color(0, 0), self.color(0, 255, 30), self.color(120)):
            self.assertFalse(Detector().process(frame)[0]["red"]["led"])

    # Проверяет запрет нулевого порога включения, обратного порядка порогов и доли больше
    # единицы.
    def test_invalid(self):
        for p in ((0, 0), (0.03, 0.07), (1.2, 0.7)):
            with self.assertRaises(ValueError):
                Detector(*p)

    # Расставляет одиночные красные точки. После морфологического открытия ядром 3 × 3 их
    # площадь должна стать нулевой.
    def test_impulse(self):
        im = self.color(0, 0)
        im[::4, ::4] = (0, 0, 255)
        self.assertEqual(Detector().process(im)[0]["red"]["ratio"], 0)

    # Сравнивает первое и повторное сообщение для одинакового кадра: сначала две команды и две
    # доли, затем только две доли.
    def test_publish_changes(self):
        d = Detector()
        v = d.process(self.color(0))[0]
        self.assertEqual(len(list(messages(v, True))), 4)
        self.assertEqual(len(list(messages(d.process(self.color(0))[0], False))), 2)


if __name__ == "__main__":
    unittest.main()
