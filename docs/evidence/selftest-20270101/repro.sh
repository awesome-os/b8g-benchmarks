#!/bin/sh
# Rebuild and re-run the selftest, then regenerate a receipt.
set -eu
mkdir -p build
clang -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude src/b8g_bench_selftest.c -o build/b8g_bench_selftest
node scripts/emit-receipt.mts build/b8g_bench_selftest selftest-20270101-repro
