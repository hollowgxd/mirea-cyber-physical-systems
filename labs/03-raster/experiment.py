from raster import *
import json

d = Path("results")
d.mkdir(exist_ok=True)
im = example()
im.save(d / "bridge.png")
all_runs = {}
# Для одного и того же моста получатся девять сочетаний: три порога и три способа обхода.
for t in (64, 128, 192):
    m = threshold(im, t)
    for kind in ("rows", "cols", "snake"):
        code, stats = generate(m, kind)
        # Побайтовое равенство означает, что по полученным ходам восстановились все чёрные
        # пиксели.
        assert threshold(preview(code, m.size, 0.2), 150).tobytes() == m.tobytes()
        all_runs[f"{t}/{kind}"] = dict(black_pixels=m.histogram()[0], **stats)
        # Сохраняем для просмотра один вариант, а численные результаты всех девяти пишем в JSON.
        if t == 128 and kind == "snake":
            (d / "bridge.gcode.txt").write_text(code)
            m.save(d / "mask.png")
            preview(code, im.size, 0.2).save(d / "preview.png")
(d / "comparison.json").write_text(json.dumps(all_runs, indent=2))
for a, b in all_runs.items():
    print(a, b)
