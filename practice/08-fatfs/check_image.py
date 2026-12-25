"""python check_image.py card.img — независимая проверка после ./check card.img."""

from pathlib import Path
import sys
from pyfatfs.PyFatFS import PyFatFS

# Открываем полученный образ только для чтения с помощью другой библиотеки, независимо от FatFs.
fs = PyFatFS(sys.argv[1], read_only=True)
try:
    data = fs.readbytes("LOG.TXT")
finally:
    fs.close()
# Сверяем пять строк с протоколом, а длину — в байтах с учётом пар CR и LF.
reference = Path("results/run.txt").read_text().splitlines()[-5:]
assert data.decode().splitlines() == reference and len(data) == 52
Path("results/LOG.TXT").write_bytes(data)
print("Independent check: LOG.TXT, 52 bytes, 5 matching records")
