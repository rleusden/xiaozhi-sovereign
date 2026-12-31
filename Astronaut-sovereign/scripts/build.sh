#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Build one firmware image.
#
#   scripts/build.sh <bringup|minimal|petra|demo> [character folder]
#
# app/config/local.config (your product ID) is added when it exists.
# Results go to out/<profile>/, or out/<profile>-private/ when the character
# folder is private, so that a private image never ends up in a release file.
set -euo pipefail
cd "$(dirname "$0")/.."
root=$PWD

profile=${1:-}
character=${2:-assets/characters/placeholder}
sdk=${TUYAOPEN_DIR:-$root/sdk}
out=out/$profile
case "$profile" in bringup|minimal|petra|demo) ;; *) echo "Choose bringup, minimal, petra or demo" >&2; exit 1 ;; esac
if [[ "$character" != assets/characters/placeholder || -f app/config/local.config ]]; then
    out=out/$profile-private
fi
if [ -f app/config/local.config ] && grep -Eq 'CONFIG_(BOARD_CHOICE_)?A53M_' app/config/local.config; then
    echo "Legacy board settings in app/config/local.config. See docs/build.md before building." >&2
    exit 1
fi
if ! grep -qs '^config BOARD_CHOICE_TAIKONGREN_V1_2$' "$sdk/boards/T5AI/Kconfig"; then
    echo "SDK not ready in $sdk. Run scripts/setup_sdk.sh first." >&2
    exit 1
fi
if ! grep -qs upgrade_approve "$sdk/src/tuya_cloud_service/cloud/tuya_iot.c"; then
    echo "The SDK would install updates without asking. Run scripts/setup_sdk.sh first." >&2
    exit 1
fi

if ! grep -qs tal_kv_erase_damaged "$sdk/src/tal_kv/src/tal_kv.c"; then
    echo "The SDK could erase the licence by itself. Run scripts/setup_sdk.sh first." >&2
    exit 1
fi

python3 scripts/gen_character.py "$character" app/generated/character_data.c

# Refresh the board folder inside the SDK.
rm -rf "$sdk/boards/T5AI/TAIKONGREN_V1_2"
cp -r boards/taikongren "$sdk/boards/T5AI/TAIKONGREN_V1_2"

cp "app/config/$profile.config" app/app_default.config
if [ -f app/config/local.config ]; then
    cat app/config/local.config >> app/app_default.config
elif [ "$profile" != bringup ]; then
    echo "Note: no app/config/local.config, so this image has no product ID and stays offline."
fi

rm -rf app/.build app/dist
set +u # the SDK's activation script uses unset variables
. "$sdk/export.sh"
set -u
(cd app && tos.py build)

elf=$(echo app/dist/*/debug/bk7258_ap/app.elf)
symbols=$(arm-none-eabi-nm "$elf" 2>/dev/null || "$(ls -d "$sdk"/platform/tools/gcc-arm*/bin | head -1)/arm-none-eabi-nm" "$elf")
if grep -qE ' (tuyaopen_license_(read|write)|tuya_authorize_(init|read))' <<< "$symbols"; then
    echo "Build rejected: the image contains the SDK's OTP licence code." >&2
    exit 1
fi

shopt -s nullglob
images=(app/dist/*/*_QIO_*.bin app/dist/*/*_UA_*.bin app/dist/*/*_UG_*.bin)
if [ ${#images[@]} -ne 3 ]; then
    echo "Build failed: expected QIO, UA and UG images." >&2
    exit 1
fi
# Test interfaces must be absent, not just inactive, when switched off.
absent=()
grep -q '^CONFIG_ASTRO_PETRA=y' app/.build/cache/using.config || absent+=("@PETRA" "line_too_long")
grep -q '^CONFIG_ASTRO_HW_TEST=y' app/.build/cache/using.config || absent+=("hw batt" "hardware tests")
python3 "$root/scripts/check_image.py" "${images[0]}" "${absent[@]}"

rm -rf "$out"
mkdir -p "$out"
cp "${images[@]}" "$out/"
cp "$elf" "$out/app.elf" # to decode crash logs
(cd "$out" && sha256sum -- *.bin > SHA256SUMS && md5sum -- *_UG_*.bin > MD5-for-ota-approve && cat SHA256SUMS)
echo "Images are in $out"
