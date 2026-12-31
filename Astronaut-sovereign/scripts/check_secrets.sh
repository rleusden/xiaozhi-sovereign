#!/usr/bin/env bash
# SPDX-License-Identifier: Apache-2.0
# Stop private files and values that look like Tuya credentials from being
# shared. Checks tracked files, or the whole folder when git is not used.
set -euo pipefail
cd "$(dirname "$0")/.."
if git rev-parse --is-inside-work-tree >/dev/null 2>&1; then
    list() { git ls-files -z --cached --others --exclude-standard; }
else
    list() { find . -type f -not -path './sdk/*' -not -path './out/*' -not -path './app/.build/*' \
        -not -path './app/dist/*' -not -path './app/generated/*' -not -path './app/app_default.config' \
        -not -path './assets/characters/private*' -print0; }
fi
bad=0
while IFS= read -r -d '' file; do
    case "$file" in
    *local.config | *app_default.config | *private/* | *characters/private* | *.bin | *.elf)
        echo "private or binary file: $file"; bad=1 ;;
    esac
    # UUID: "uuid" or "tuya" + 16 characters. AuthKey: 32 mixed letters and digits.
    if grep -IPnoq '(?<![A-Za-z0-9])(uuid|tuya)[0-9a-f]{16}(?![A-Za-z0-9])' "$file" ||
        grep -IPoh '(?<![A-Za-z0-9_])(?=[A-Za-z0-9]*[0-9])(?=[A-Za-z0-9]*[a-z])(?=[A-Za-z0-9]*[A-Z])[A-Za-z0-9]{32}(?![A-Za-z0-9_])' "$file" | grep -q .; then
        echo "looks like a credential: $file"; bad=1
    fi
    if grep -IPq '^CONFIG_TUYA_PRODUCT_ID="(?!your_product_id)[^"]+"' "$file"; then
        echo "product ID: $file"; bad=1
    fi
done < <(list)
[ $bad -eq 0 ] && echo "No private files or credentials found."
exit $bad
