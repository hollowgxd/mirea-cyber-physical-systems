# ПР OpenCV. Запуск на ПК

[Отчёт](REPORT.md) · [Все работы](../../README.md)

python -m pip install numpy opencv-python-headless==4.13.0.92

```bash
python vision.py
```

Программа создаёт временный файл MJPG 400 × 240, 15 кадров/с, в нём 45 кадров. Контроль: по четыре участка на кадр и одна уменьшенная фигура. Полученные площади хранятся в results/areas.csv, кадр и его преобразования — в results/pipeline.png. Камера не требуется.

Дополнительная часть использует MediaPipe Tasks и YOLOv8n через CPU. Для среды с несколькими сборками OpenCV рекомендуется раздельное окружение с одной сборкой cv2 версии 4.x. Проверенные версии:


```bash
python -m pip install onnxruntime==1.32.0 absl-py flatbuffers sounddevice cffi matplotlib
python -m pip install --no-deps mediapipe==0.10.32
python vision.py --fetch
```

Ключ --fetch явно разрешает получить открытые контрольные данные и модели (суммарно около 27 МиБ) во временную папку. Все URL и SHA-256 указаны в assets в начале программы. Снимки и веса не входят в пакет, обрабатываются локально, не пересылаются на сервис распознавания. Если файлы уже сохранены, вместо --fetch задайте --assets /папка. Сохраняются только схема координат и агрегированные измерения.

Источники: scikit-image 0.24, astronaut (NASA, общественное достояние); демонстрационный пример MediaPipe woman_hands.jpg и модели Hand/Pose Landmarker, Google AI Edge; ONNX-экспорт YOLOv8n из unileon-robotics/YOLO8-ONNX версии 66e5888954d3454da709847e77b36df31f756aa9. Применение моделей — в соответствии с их лицензиями; результаты не являются оценкой общей точности сети.
