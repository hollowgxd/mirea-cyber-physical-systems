"""Синтетические кадры. Интеграционный тест через собственный loopback-брокер."""

import asyncio, socket, json, csv, queue
from amqtt.broker import Broker
from cv_red_mqtt import *
from threading import Event

R = Path("results")
R.mkdir(exist_ok=True)


# Создаёт 11 кадров с прямоугольниками известной площади. На кадре 9 красный цвет разбит на
# маленькие пятна: по общей площади их много, но крупного объекта нет.
def frames():
    # contourArea учитывает расстояние между крайними пикселями.
    for i, h in enumerate([0, 24, 40, 48, 42, 36, 32, 31, 60, 0, 0]):
        frame = np.full((240, 320, 3), 233, np.uint8)
        if h:
            cv.rectangle(frame, (26, 100), (74, 100 + h), (0, 0, 230), -1)
        if i in (4, 5, 6, 7, 8):
            cv.rectangle(frame, (202, 100), (262, 150), (0, 187, 0), -1)
        if i == 9:
            for j in range(12):
                x, y = 8 + (j % 6) * 48, 85 + (j // 6) * 40
                cv.rectangle(frame, (x, y), (x + 18, y + 18), (0, 0, 240), -1)
        yield frame


# Запускает локальных подписчика и издателя. Сверяет каждое принятое сообщение с отправленным и
# состояния ламп с ожидаемыми. Затем отдельно сравнивает пять пар порогов.
def client_test(port):
    received = queue.Queue()
    ready = Event()
    sub = mqtt.Client(mqtt.CallbackAPIVersion.VERSION2)

    # После подключения подписывается на все темы внутри cv/. Символ # охватывает и команды, и
    # измерения.
    def conn(c, u, flags, rc, props):
        c.subscribe("cv/#", qos=1)

    # Сигнализирует о получении ответа на подписку. Издатель ждёт этот сигнал перед первым
    # кадром, иначе можно пропустить начало опыта.
    def ack(c, u, mid, rc, props):
        ready.set()

    # Забирает сообщение в сетевом потоке, декодирует значение и кладёт пару «тема, значение» в
    # очередь для основного теста.
    def got(c, u, msg):
        received.put((msg.topic, msg.payload.decode()))

    sub.on_connect = conn
    sub.on_subscribe = ack
    sub.on_message = got
    sub.connect("127.0.0.1", port)
    sub.loop_start()
    pub = None
    try:
        assert ready.wait(6)
        pub = connect("127.0.0.1", port)
        frameset = list(frames())
        d = Detector()
        log = []
        display = []
        msglog = []
        for i, frame in enumerate(frameset):
            s, m = d.process(frame)
            items = list(messages(s, i == 0))
            send(pub, items)
            pulled = [received.get(timeout=5) for _ in items]
            assert sorted(pulled) == sorted([(t, v) for t, v, _ in items])
            msglog.extend([f"{i:02} {t} {v}" for t, v in pulled])
            for c in ("red", "green"):
                assert s[c]["led"] == int((i in (3, 4, 5, 8)) if c == "red" else 4 <= i <= 8)
            log.append(
                [
                    i,
                    s["red"]["ratio"],
                    s["red"]["all"],
                    s["red"]["led"],
                    s["green"]["ratio"],
                    s["green"]["led"],
                ]
            )
            if i in (2, 3, 4, 6, 8, 9):
                a = annotate(frame, s)
                cv.putText(
                    a,
                    f"#{i}",
                    (8, 225),
                    cv.FONT_HERSHEY_SIMPLEX,
                    0.62,
                    (55, 67, 81),
                    1,
                    cv.LINE_AA,
                )
                display.append(
                    cv.copyMakeBorder(a, 3, 3, 3, 3, cv.BORDER_CONSTANT, value=(255, 255, 255))
                )
            print(
                f"{i:02}: red={s['red']['ratio']:.4f} LED={s['red']['led']} green={s['green']['ratio']:.4f} LED={s['green']['led']}"
            )
        with (R / "packets.txt").open("w") as f:
            f.write("\n".join(msglog) + "\n")
        with (R / "metrics.csv").open("w") as f:
            w = csv.writer(f)
            w.writerow(["frame", "red", "red_all", "red_led", "green", "green_led"])
            w.writerows(log)
        cv.imwrite(
            str(R / "frames.png"), np.vstack((np.hstack(display[:3]), np.hstack(display[3:])))
        )
        # Повторный запуск с другими порогами, та же последовательность.
        summary = []
        for threshold in (0.01, 0.02, 0.03, 0.04, 0.05):
            det = Detector(threshold, threshold * 2 / 3)
            seq = [det.process(v)[0]["red"]["led"] for v in frameset]
            summary.append(
                [
                    threshold,
                    threshold * 2 / 3,
                    sum(seq),
                    sum(int(a != b) for a, b in zip(seq, seq[1:])),
                ]
            )
        (R / "thresholds.json").write_text(json.dumps(summary, indent=2))
        assert log[9][2] > 0.03 > log[9][1] and log[9][3] == 0
        print(
            f"PASS: {len(frameset)} frames, {len(msglog)} messages received; no missing topic or value."
        )
    finally:
        if pub:
            pub.disconnect()
            pub.loop_stop()
        sub.disconnect()
        sub.loop_stop()


# Выбирает локальный порт, запускает брокер только на 127.0.0.1 и вызывает проверку в отдельном
# потоке. В блоке finally выключает брокер даже при ошибке.
async def main():
    with socket.socket() as s:
        s.bind(("127.0.0.1", 0))
        port = s.getsockname()[1]
    cfg = {
        "listeners": {"default": {"type": "tcp", "bind": f"127.0.0.1:{port}"}},
        "plugins": {
            "amqtt.plugins.authentication.AnonymousAuthPlugin": {"allow_anonymous": True}
        },
    }
    broker = Broker(cfg)
    await broker.start()
    try:
        await asyncio.to_thread(client_test, port)
    finally:
        await broker.shutdown()


if __name__ == "__main__":
    asyncio.run(main())
