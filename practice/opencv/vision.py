"""Учебный эксперимент без камеры. Python 3.12. Подробнее в REPORT.md."""

import argparse, tempfile, hashlib, json
from pathlib import Path
from urllib.request import urlopen
import cv2 as cv
import numpy as np

cv.setNumThreads(2)
out = Path("results")
out.mkdir(exist_ok=True)
assets = {
    "astro.png": (
        "https://raw.githubusercontent.com/scikit-image/scikit-image/v0.24.0/skimage/data/astronaut.png",
        "88431cd9653ccd539741b555fb0a46b61558b301d4110412b5bc28b5e3ea6cb5",
    ),
    "hands.jpg": (
        "https://storage.googleapis.com/mediapipe-tasks/hand_landmarker/woman_hands.jpg",
        "70cbeb38e198c9862202e0979c21a99b40ca980d3e7b250176c85b1636a40f12",
    ),
    "hand.task": (
        "https://storage.googleapis.com/mediapipe-models/hand_landmarker/hand_landmarker/float16/1/hand_landmarker.task",
        "fbc2a30080c3c557093b5ddfc334698132eb341044ccee322ccf8bcf3607cde1",
    ),
    "pose.task": (
        "https://storage.googleapis.com/mediapipe-models/pose_landmarker/pose_landmarker_lite/float16/1/pose_landmarker_lite.task",
        "59929e1d1ee95287735ddd833b19cf4ac46d29bc7afddbbf6753c459690d574a",
    ),
    "yolov8n.onnx": (
        "https://huggingface.co/unileon-robotics/YOLO8-ONNX/resolve/66e5888954d3454da709847e77b36df31f756aa9/yolov8n.onnx",
        "fa2c856b0effedce4f49fffd121f438247a64c8f633bf0e6d5e5960e869ccc5a",
    ),
}


# Проверяет контрольные суммы изображений и моделей. Недостающие материалы скачиваются только
# при разрешённом fetch. Без выбора режима с моделями этот шаг не нужен.
def prepare(path, fetch):
    for k, (url, h) in assets.items():
        dest = path / k
        if not dest.is_file() and fetch:
            with urlopen(url, timeout=60) as fd:
                raw = fd.read(20_000_000)
            if hashlib.sha256(raw).hexdigest() != h:
                raise ValueError(k)
            dest.write_bytes(raw)
        if hashlib.sha256(dest.read_bytes()).hexdigest() != h:
            raise ValueError(k)


# Рисует кадр с четырьмя движущимися кругами. Третий круг специально меньше остальных: радиус 13
# вместо 20 пикселей. Это известный заранее пример отклонения размера.
def frame(j):
    im = np.full((240, 400, 3), [241, 237, 230], np.uint8)
    cv.line(im, (18, 176), (382, 176), (106, 88, 60), 3)
    cv.rectangle(im, (12, 44), (388, 174), (188, 195, 198), 1)
    for i, r in enumerate([20, 20, 13, 20]):
        x = 36 + i * 77 + j * 2
        cv.circle(im, (x, 110), r, (16, 83, 217), -1)
    cv.putText(
        im,
        f"BATCH A  |  {j:02d}",
        (17, 29),
        cv.FONT_HERSHEY_SIMPLEX,
        0.65,
        (67, 56, 37),
        2,
        cv.LINE_AA,
    )
    return im


# Выделяет цветовой диапазон в HSV и удаляет мелкие помехи. Сортирует контуры слева направо,
# отбрасывает совсем мелкие и сравнивает остальные с интервалом 950–1450 квадратных пикселей.
def process(im):
    hsv = cv.cvtColor(im, cv.COLOR_BGR2HSV)
    mask = cv.inRange(hsv, (0, 120, 110), (22, 255, 255))
    mask = cv.morphologyEx(mask, cv.MORPH_OPEN, np.ones((3, 3), np.uint8))
    objects, _ = cv.findContours(mask, cv.RETR_EXTERNAL, cv.CHAIN_APPROX_SIMPLE)
    records = []
    shown = im.copy()
    # Безымянная функция lambda берёт левую координату рамки. После сортировки третий круг
    # всегда проверяется третьим.
    for c in sorted(objects, key=lambda v: cv.boundingRect(v)[0]):
        area = cv.contourArea(c)
        if area < 100:
            continue
        x, y, w, h = cv.boundingRect(c)
        good = 950 <= area <= 1450
        color = (105, 112, 5) if good else (43, 35, 194)
        cv.rectangle(shown, (x - 4, y - 4), (x + w + 4, y + h + 4), color, 2)
        cv.putText(
            shown,
            "OK" if good else "SIZE",
            (x - 3, 72),
            cv.FONT_HERSHEY_SIMPLEX,
            0.47,
            color,
            1,
            cv.LINE_AA,
        )
        records.append([area, good])
    return records, shown, mask


# Записывает ролик из 45 кадров в MJPG и читает его обратно. Проверяет результат уже после
# сжатия. В каждом кадре из четырёх объектов только третий должен получить метку SIZE.
def video(path):
    movie = str(path / "demo.avi")
    w = cv.VideoWriter(movie, cv.VideoWriter_fourcc(*"MJPG"), 15, (400, 240))
    if not w.isOpened():
        raise RuntimeError("MJPG")
    for j in range(45):
        w.write(frame(j))
    w.release()
    cap = cv.VideoCapture(movie)
    series = []
    count = 0
    while cap.isOpened():
        ok, im = cap.read()
        if not ok:
            break
        rec, shown, mask = process(im)
        if count == 0:
            mono = cv.cvtColor(im, cv.COLOR_BGR2GRAY)
            gray = cv.GaussianBlur(mono, (5, 5), 1.2)
            edges = cv.Canny(gray, 45, 115)
            cv.imwrite(
                str(out / "pipeline.png"),
                np.vstack(
                    (
                        np.hstack((im, cv.cvtColor(edges, cv.COLOR_GRAY2BGR))),
                        np.hstack((cv.cvtColor(mask, cv.COLOR_GRAY2BGR), shown)),
                    )
                ),
            )
            mini = cv.resize(im, (200, 120), interpolation=cv.INTER_AREA)
            assert mini.shape == (120, 200, 3)
        assert [r[1] for r in rec] == [True, True, False, True]
        series.append([count] + [it[0] for it in rec])
        count += 1
    cap.release()
    assert count == 45
    np.savetxt(
        out / "areas.csv", series, fmt="%.1f", delimiter=",", header="frame,a,b,c,d", comments=""
    )
    x = np.array(series)[:, 1:]
    return dict(
        frames=count,
        objects=count * 4,
        rejects=count,
        valid_range=[x[:, [0, 1, 3]].min(), x[:, [0, 1, 3]].max()],
        small_range=[x[:, 2].min(), x[:, 2].max()],
    )


# Вписывает изображение в размер входа YOLO с полями, выбирает класс человека и убирает
# дублирующие рамки. Чтобы вернуться к исходным координатам, вычитает поля и делит на масштаб.
def person(sess, im):
    inp = sess.get_inputs()[0]
    _, _, h, w = inp.shape
    ih, iw = im.shape[:2]
    k = min(w / iw, h / ih)
    sw, sh = round(k * iw), round(k * ih)
    px = (w - sw) // 2
    py = (h - sh) // 2
    letter = np.full((h, w, 3), 114, np.uint8)
    letter[py : py + sh, px : px + sw] = cv.resize(im, (sw, sh))
    image = cv.dnn.blobFromImage(letter, 1 / 255.0, (w, h), swapRB=True)
    preds = sess.run(None, {inp.name: image})[0][0].T
    boxes = []
    scores = []
    for row in preds:
        if np.argmax(row[4:]) != 0 or row[4] < 0.4:
            continue
        cx, cy, bw, bh = row[:4]
        boxes.append(
            [
                round((cx - bw / 2 - px) / k),
                round((cy - bh / 2 - py) / k),
                round(bw / k),
                round(bh / k),
            ]
        )
        scores.append(float(row[4]))
    # Несколько перекрывающихся рамок могут описывать одного человека. NMS оставляет более
    # уверенные ответы.
    idx = np.array(cv.dnn.NMSBoxes(boxes, scores, 0.4, 0.45)).ravel()
    return [dict(box=boxes[i], score=round(scores[i], 4)) for i in idx]


# Запускает на двух изображениях три независимых подхода: каскад для лиц, YOLO для фигуры и
# MediaPipe для точек тела и кистей. Наносит результаты на пустой фон. Личность человека не
# определяется.
def ml(root):
    import mediapipe as mp, onnxruntime as ort

    V = mp.tasks.vision
    opts = ort.SessionOptions()
    opts.intra_op_num_threads = 2
    net = ort.InferenceSession(
        str(root / "yolov8n.onnx"), sess_options=opts, providers=["CPUExecutionProvider"]
    )
    result = {}
    poseOpts = V.PoseLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_path=str(root / "pose.task"))
    )
    handOpts = V.HandLandmarkerOptions(
        base_options=mp.tasks.BaseOptions(model_asset_path=str(root / "hand.task")), num_hands=2
    )
    classifier = cv.CascadeClassifier(
        cv.data.haarcascades + "haarcascade_frontalface_default.xml"
    )
    with (
        V.PoseLandmarker.create_from_options(poseOpts) as pose,
        V.HandLandmarker.create_from_options(handOpts) as hand,
    ):
        for name in ("astro.png", "hands.jpg"):
            im = cv.imread(str(root / name))
            h, w = im.shape[:2]
            faces = classifier.detectMultiScale(
                cv.cvtColor(im, cv.COLOR_BGR2GRAY), 1.1, 6, minSize=(55, 55)
            )
            p = mp.Image.create_from_file(str(root / name))
            points = pose.detect(p).pose_landmarks
            hands = hand.detect(p).hand_landmarks
            detections = person(net, im)
            result[name] = dict(
                width=w,
                height=h,
                faces=np.asarray(faces).tolist(),
                pose=[len(o) for o in points],
                hands=[len(o) for o in hands],
                person=detections,
            )
            drawing = np.full_like(im, 248)
            for x, y, a, b in faces:
                cv.rectangle(drawing, (x, y), (x + a, y + b), (37, 103, 206), 3)
            for q in detections:
                x, y, a, b = q["box"]
                cv.rectangle(drawing, (x, y), (x + a, y + b), (175, 104, 39), 3)
            for obj in points:
                for i in range(11, len(obj)):
                    u = obj[i]
                    if u.visibility >= 0.5:
                        cv.circle(drawing, (int(u.x * w), int(u.y * h)), 6, (88, 115, 126), -1)
            for obj in hands:
                for i in range(1, 21):
                    e = obj[i]
                    s = obj[0 if i % 4 == 1 else i - 1]
                    a, b = (int(s.x * w), int(s.y * h)), (int(e.x * w), int(e.y * h))
                    cv.line(drawing, a, b, (108, 132, 51), 4)
                    cv.circle(drawing, b, 6, (63, 73, 30), -1)
            cv.imwrite(
                str(out / (name.split(".")[0] + "_map.png")),
                cv.resize(drawing, (500, round(500 * h / w)), interpolation=cv.INTER_AREA),
            )
    return result


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--assets", type=Path)
    mode.add_argument("--fetch", action="store_true")
    a = ap.parse_args()
    report = {}
    with tempfile.TemporaryDirectory() as td:
        folder = Path(td)
        report["video"] = video(folder)
        if a.fetch or a.assets:
            src = a.assets or folder
            prepare(src, a.fetch)
            report["ml"] = ml(src)
    name = "measurements" if "ml" in report else "base"
    (out / (name + ".json")).write_text(json.dumps(report, indent=2))
    print(report)
