"""Красный/зелёный в видеопотоке. Запуск без --broker не передаёт данные."""

import argparse, time
from pathlib import Path
import cv2 as cv
import numpy as np
from threading import Event
import paho.mqtt.client as mqtt


class Detector:
    # Задаёт пороги включения и выключения и запоминает исходное состояние двух индикаторов. При
    # off больше on условия переключения противоречили бы друг другу.
    def __init__(self, on=0.03, off=0.02):
        if not 0 <= off <= on <= 1 or not on:
            raise ValueError("0 ≤ off ≤ on ≤ 1; on > 0")
        self.on, self.off = on, off
        self.state = {"red": False, "green": False}

    # Переводит кадр из BGR в HSV и выделяет красный и зелёный. Решение принимает по площади
    # самого большого контура, а не сумме цветных пикселей. Между порогами остаётся предыдущее
    # состояние.
    def process(self, frame):
        hsv = cv.cvtColor(frame, cv.COLOR_BGR2HSV)
        # В шкале OpenCV красный попадает и в начало, и в конец диапазона H. Объединяем эти две
        # маски.
        masks = {
            "red": cv.inRange(hsv, (0, 100, 80), (10, 255, 255))
            | cv.inRange(hsv, (170, 100, 80), (179, 255, 255)),
            "green": cv.inRange(hsv, (38, 100, 80), (85, 255, 255)),
        }
        stats = {}
        for color, mask in masks.items():
            mask = cv.morphologyEx(mask, cv.MORPH_OPEN, np.ones((3, 3), np.uint8))
            items, _ = cv.findContours(mask, cv.RETR_EXTERNAL, cv.CHAIN_APPROX_SIMPLE)
            max_area = max((cv.contourArea(c) for c in items), default=0)
            # Делим на площадь всего кадра. Площадь контура и число включённых пикселей — разные
            # величины.
            ratio = max_area / mask.size
            old = self.state[color]
            # В промежутке между off и on ничего не присваиваем: это и есть память гистерезиса.
            if ratio >= self.on:
                self.state[color] = True
            elif ratio <= self.off:
                self.state[color] = False
            stats[color] = {
                "ratio": ratio,
                "all": cv.countNonZero(mask) / mask.size,
                "led": int(self.state[color]),
                "changed": old != self.state[color],
            }
            masks[color] = mask
        return stats, masks


# Формирует сообщения по темам MQTT. Команды для светодиодов идут в первом кадре и при
# изменениях с флагом retain, а доли площадей публикуются каждый кадр без сохранения у брокера.
def messages(stats, first, prefix="cv"):
    for c, q in stats.items():
        if first or q["changed"]:
            yield f"{prefix}/{c}", str(q["led"]), True
        yield f"{prefix}/{c}_ratio", f"{q['ratio']:.6f}", False


# Подключает издателя к брокеру и запускает обработку сетевых событий. Если за шесть секунд
# брокер не подтвердит подключение, останавливает сетевой цикл и сообщает об ошибке.
def connect(host, port):
    ok = Event()
    p = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)

    # Обработчик ответа брокера. Сигнал ok выставляется только при успешном подключении. Это
    # разрешает функции connect вернуть готовый клиент.
    def connected(client, data, flags, reason, props):
        if not reason.is_failure:
            ok.set()

    p.on_connect = connected
    p.connect(host, port, keepalive=20)
    p.loop_start()
    if not ok.wait(6):
        p.loop_stop()
        raise ConnectionError("Нет ответа брокера")
    return p


# Отправляет сообщения с QoS 1 и ждёт подтверждения брокера. Ответ брокера не доказывает, что
# лампа загорелась: приёмник проверяется отдельно.
def send(client, items):
    for topic, value, retain in items:
        receipt = client.publish(topic, value, qos=1, retain=retain)
        receipt.wait_for_publish(timeout=4)
        if not receipt.is_published():
            raise TimeoutError(topic)


# Наносит на копию кадра доли площадей и состояния индикаторов. Исходный кадр остаётся чистым
# для повторной обработки.
def annotate(frame, stats):
    shown = frame.copy()
    for i, c in enumerate(("red", "green")):
        q = stats[c]
        text = f"{c.upper()} {q['ratio']:.3f} LED {q['led']}"
        cv.putText(
            shown,
            text,
            (7, 19 + 19 * i),
            cv.FONT_HERSHEY_SIMPLEX,
            0.45,
            (35, 40, 47),
            1,
            cv.LINE_AA,
        )
    return shown


# Читает видео или камеру, передаёт кадры детектору и при заданном брокере отправляет
# результаты. В конце пытается выключить оба индикатора. Без параметра broker работает локально.
def run(opt):
    d = Detector(
        opt.area_thr, opt.off if opt.off is not None else min(0.02, opt.area_thr * 2 / 3)
    )
    camera = cv.VideoCapture(opt.camera if opt.camera is not None else opt.video)
    if not camera.isOpened():
        raise OSError("Источник недоступен")
    p = None
    try:
        if opt.broker:
            p = connect(opt.broker, opt.port)
        i = 0
        while True:
            ok, frame = camera.read()
            if not ok:
                break
            stats, m = d.process(frame)
            items = list(messages(stats, i == 0, opt.prefix))
            if p:
                send(p, items)
            print(i, items, flush=True)
            if opt.show:
                cv.imshow("Detector", annotate(frame, stats))
                cv.imshow("Mask", m["red"] | m["green"])
                if cv.waitKey(1) == 27:
                    break
            i += 1
            if opt.delay > 0:
                time.sleep(opt.delay)
            if opt.limit and i >= opt.limit:
                break
    finally:
        if p:
            try:
                send(p, [(f"{opt.prefix}/{c}", "0", True) for c in d.state])
            finally:
                p.disconnect()
                p.loop_stop()
        camera.release()
        if opt.show:
            cv.destroyAllWindows()


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    group = ap.add_mutually_exclusive_group(required=True)
    group.add_argument("--camera", type=int)
    group.add_argument("--video")
    ap.add_argument("--broker")
    ap.add_argument("--port", type=int, default=1883)
    ap.add_argument("--prefix", default="cv")
    ap.add_argument("--area_thr", type=float, default=0.03)
    ap.add_argument("--off", type=float)
    ap.add_argument("--show", action="store_true")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--delay", type=float, default=0.1)
    run(ap.parse_args())
