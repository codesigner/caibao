#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
binary=$(mktemp)
trap 'rm -f "$binary"' EXIT
"${CXX:-c++}" -std=c++17 -Wall -Wextra -Werror -pedantic \
  -Ifirmware/main/boards/waveshare/esp32-s3-touch-amoled-2.16 \
  tests/navigation_test.cc -o "$binary"
"$binary"
echo "Navigation tests passed"
