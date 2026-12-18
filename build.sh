#!/bin/sh
set -eu
cd "$(dirname "$0")/firmware"
exec python3 scripts/build.py waveshare/esp32-s3-touch-amoled-2.16 \
    --name esp32-s3-touch-amoled-2.16 --language zh-CN --wake-word caibao "$@"
