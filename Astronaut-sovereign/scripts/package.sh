#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Create versioned release files in out/releases, or in $1.
set -euo pipefail
cd "$(dirname "$0")/.."
target=$(realpath "${1:-$PWD/out/releases}")
mkdir -p "$target"
versions=$(grep -h '^CONFIG_PROJECT_VERSION=' app/config/*.config | grep -v local | sort -u | cut -d'"' -f2)
if [ "$(wc -l <<< "$versions")" -ne 1 ]; then
    echo "The profiles have different versions:" $versions >&2
    exit 1
fi
grep -q "^## $versions " CHANGELOG.md || { echo "CHANGELOG.md has no entry for $versions." >&2; exit 1; }
scripts/check_secrets.sh

project="$target/astronaut-sovereign-$versions.tar.gz"
bringup="$target/astro-bringup-$versions.zip"
for file in "$project" "$bringup"; do
    [ ! -e "$file" ] || { echo "$file exists. Raise the version instead of replacing a release." >&2; exit 1; }
done
tar --owner=0 --group=0 --transform "s,^\.,astronaut-sovereign-$versions," \
    --exclude=./sdk --exclude=./out --exclude=./app/.build --exclude=./app/dist --exclude=./app/generated \
    --exclude=./app/app_default.config --exclude=./app/config/local.config --exclude=./app/private \
    --exclude='./assets/characters/private*' --exclude=__pycache__ --exclude=.git -czf "$project" .
echo "$project"
if compgen -G "out/bringup/*_QIO_$versions.bin" > /dev/null; then
    python3 - "$bringup" "astro-bringup-$versions" out/bringup <<'P'
import sys, zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(Path(sys.argv[3]).iterdir()):
        if f.name != "MD5-for-ota-approve":
            z.write(f, f"{sys.argv[2]}/{f.name}")
P
    echo "$bringup"
fi
