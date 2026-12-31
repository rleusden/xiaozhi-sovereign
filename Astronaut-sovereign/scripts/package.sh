#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Create versioned release files in out/releases, or in $1.
set -euo pipefail
cd "$(dirname "$0")/.."
target=$(realpath -m "${1:-$PWD/out/releases}")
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
git diff --quiet HEAD -- . || { echo "Commit or set aside local edits before packaging." >&2; exit 1; }
git archive --format=tar.gz --prefix="astronaut-sovereign-$versions/" -o "$project" HEAD -- .
echo "$project"
if compgen -G "out/bringup/*_QIO_$versions.bin" > /dev/null; then
    python3 - "$bringup" "astro-bringup-$versions" out/bringup <<'P'
import sys, zipfile
from pathlib import Path
with zipfile.ZipFile(sys.argv[1], "w", zipfile.ZIP_DEFLATED) as z:
    for f in sorted(Path(sys.argv[3]).iterdir()):
        if f.is_file() and not f.is_symlink() and (f.suffix == ".bin" or f.name == "SHA256SUMS"):
            z.write(f, f"{sys.argv[2]}/{f.name}")
P
    echo "$bringup"
fi
