#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Tests that need no device (gcc, python3, python3-pil).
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
# The storage test uses the SDK's own files, so it needs the patched SDK.
kv=${TUYAOPEN_DIR:-$PWD/sdk}/src/tal_kv
if grep -qs tal_kv_erase_damaged "$kv/src/tal_kv.c"; then
    gcc -std=gnu99 -w -g -fsanitize=address,undefined -fno-sanitize-recover -DLFS_CONFIG=lfs_config.h \
        -Itests/sdk_stubs "-I$kv/include" "-I$kv/littlefs" "-I$kv/port" tests/test_storage.c tests/sdk_stubs/stubs.c \
        "$kv/src/tal_kv.c" "$kv/littlefs/lfs.c" "$kv/littlefs/lfs_util.c" -o "$out/test_storage"
    ASAN_OPTIONS=detect_leaks=0 "$out/test_storage"
else
    echo "Storage test skipped: no patched SDK."
fi
bash "$PWD/scripts/check_secrets.sh"
