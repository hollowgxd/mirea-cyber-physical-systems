#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
# Сборка идёт во временный файл. Ловушка удаляет его и при успехе, и при ошибке.
binary="$(mktemp)"
trap 'rm -f "$binary"' EXIT
# Заголовок из tests подменяет HAL. Контроллер или программатор не нужны.
cc -std=c11 -Wall -Wextra -Werror -Itests -Iproject/Core/Inc tests/traffic_light_test.c -o "$binary"
"$binary"
