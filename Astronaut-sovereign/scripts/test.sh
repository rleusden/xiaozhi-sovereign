#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Tests that need no device and no SDK (gcc, python3, python3-pil).
set -euo pipefail
cd "$(dirname "$0")/.."
out=$(mktemp -d); trap 'rm -rf "$out"' EXIT
gcc -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover \
    -Iboards/taikongren -Iapp/include tests/test_host.c \
    boards/taikongren/taikongren_face_proto.c boards/taikongren/taikongren_battery_math.c app/src/astro_logic.c -o "$out/test_host"
"$out/test_host"
gcc -std=c99 -Wall -Wextra -Werror -g -fsanitize=address,undefined -fno-sanitize-recover \
    -Iapp/include tests/test_petra.c app/src/astro_petra_core.c -o "$out/test_petra"
"$out/test_petra"
"$out/test_petra" --demo | python3 tests/check_petra_stream.py
python3 tests/test_generator.py
bash "$PWD/scripts/check_secrets.sh"
