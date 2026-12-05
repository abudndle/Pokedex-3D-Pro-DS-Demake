#!/bin/sh
# FSB Engine host test runner
set -eu

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT HUP INT TERM

cd "$(dirname "$0")/.."

cc -std=c11 -O2 -Wall -Wextra -Werror -DC7_TEST_HOST \
  -Isource -Itools/host_stub \
  source/fsb_engine.c \
  source/memory_tracker.c \
  source/nitrofs_loader.c \
  source/lz77_decompress.c \
  tests/test_fsb_engine.c \
  -o "$TMP/test_fsb_engine"

"$TMP/test_fsb_engine"