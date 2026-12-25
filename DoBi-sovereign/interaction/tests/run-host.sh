#!/bin/sh
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for test in behavior resample conversation; do
    g++ -std=c++17 -Wall -Wextra -Werror "$test.cc" -o "$tmp/$test"
    "$tmp/$test"
done
python3 ../audio/pack.py "$tmp/prompts.h"
