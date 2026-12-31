#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Fetch the pinned TuyaOpen SDK and register the Taikongren V1.2 board in it.
# Set TUYAOPEN_DIR to use another location (default: ./sdk).
set -euo pipefail
cd "$(dirname "$0")/.."

SDK_URL=https://github.com/tuya/TuyaOpen.git
SDK_TAG=v1.10.0
SDK_COMMIT=2022c929f4df95452960757e884621eb3cf147f4
sdk=${TUYAOPEN_DIR:-$PWD/sdk}
root=$PWD

if [ ! -d "$sdk/.git" ]; then
    git clone --branch "$SDK_TAG" --recurse-submodules "$SDK_URL" "$sdk"
fi
found=$(git -C "$sdk" rev-parse HEAD)
if [ "$found" != "$SDK_COMMIT" ]; then
    echo "The SDK in $sdk is at $found, expected $SDK_COMMIT ($SDK_TAG)." >&2
    exit 1
fi
# Migrate only the exact Kconfig produced by the previous board patch.
# Leave unrelated changes and the old driver directory untouched.
kconfig="$sdk/boards/T5AI/Kconfig"
if grep -q '^config BOARD_CHOICE_A53M_ASTRONAUT$' "$kconfig"; then
    if [ "$(git hash-object "$kconfig")" != 013264c6fccb2de0143eade8142fd5a9aeb41889 ]; then
        echo "Custom T5AI Kconfig detected. Use a clean TUYAOPEN_DIR (see docs/build.md)." >&2
        exit 1
    fi
    sed -i 's/A53M_ASTRONAUT/TAIKONGREN_V1_2/g' "$kconfig"
    echo "Migrated the SDK board registration to TAIKONGREN_V1_2."
fi
for patch in "$root"/patches/*.patch; do
    if git -C "$sdk" apply --reverse --check "$patch" 2>/dev/null; then
        echo "Already applied: $(basename "$patch")"
    else
        git -C "$sdk" apply "$patch"
        echo "Applied: $(basename "$patch")"
    fi
done
echo "SDK ready in $sdk. Next: scripts/build.sh bringup"
