# b8g-benchmarks

A header-only microbenchmark harness in **strict ISO C11**, plus a receipt generator. It is the B8G-owned replacement for `third_party/google_benchmark` in the Awesome-OS Chromium atomic build (see the [B8G replacement registry](https://github.com/awesome-os/chromium-baseline/blob/main/components/content-atomic/b8g-replacements.json)).

- One header: [`include/b8g_bench.h`](include/b8g_bench.h). No dependencies beyond the C standard library (and `windows.h` / `clock_gettime` for the clock).
- Compiles clean with `-std=c11 -O2 -Wall -Wextra -Wpedantic -Werror` (Linux CI also runs ASan + UBSan).
- Output: a table, or `--json` with schema `awesome-os/b8g-bench/v1`.
- `scripts/emit-receipt.mts` turns a run into an evidence receipt (`RECEIPT.md`, `repro.sh`, `raw/results.json`, `SHA512SUMS.txt`).

## Use

```c
#include "b8g_bench.h"   /* include first: it defines _POSIX_C_SOURCE before system headers */

static void my_bench(uint64_t iters, void *ctx) {
    uint64_t acc = 0;
    for (uint64_t i = 0; i < iters; i++) acc += work(i);
    b8g_keep_u64(acc);   /* observable result: stops the optimizer from deleting the work */
}

int main(int argc, char **argv) {
    b8g_bench_case cases[] = { { "my_bench", my_bench, NULL } };
    return b8g_bench_run_all(cases, 1, argc, argv);
}
```

Options: `--json`, `--iters <N>` (skip calibration), `--trials <T>` (default 5, max 64). Each benchmark is calibrated to run about 20 ms per trial, then timed for `T` trials; the median, min and max nanoseconds per operation are reported.

`b8g_keep_u64` and `b8g_keep_ptr` use `volatile` accesses, which are observable behavior in ISO C11, so no inline assembly is needed.

## Build and run the selftest

```sh
clang -std=c11 -O2 -Wall -Wextra -Wpedantic -Werror -Iinclude src/b8g_bench_selftest.c -o build/b8g_bench_selftest -lm
./build/b8g_bench_selftest
node scripts/emit-receipt.mts build/b8g_bench_selftest my-topic    # Node 24+
```

The selftest contains three reference benchmarks (`b8g_fnv1a_64_256b`, `b8g_memcpy_4k`, `b8g_ring_64b_step`) and checks its FNV-1a implementation against published test vectors before timing anything.

## Status

`manifest.json` keeps its verification flags `false` until a receipt proves them. See `docs/evidence/` for receipts. Numbers in a receipt are valid only for the machine, compiler and commit it names.

## License

MIT. See [`LICENSE`](LICENSE).
