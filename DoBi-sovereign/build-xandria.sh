#!/bin/sh
set -eu
cd "$(dirname "$0")"
exec sudo docker run --rm -v "$PWD:/project" -w /project/interaction espressif/idf:v6.1 sh build-verified.sh
