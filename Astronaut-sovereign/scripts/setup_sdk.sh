#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Fetch the pinned TuyaOpen SDK and register the A53M board in it.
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
for patch in "$root"/patches/*.patch; do
    if git -C "$sdk" apply --reverse --check "$patch" 2>/dev/null; then
        echo "Already applied: $(basename "$patch")"
    else
        git -C "$sdk" apply "$patch"
        echo "Applied: $(basename "$patch")"
    fi
done
echo "SDK ready in $sdk. Next: scripts/build.sh bringup"
