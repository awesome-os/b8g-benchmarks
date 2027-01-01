# Receipt: b8g-benchmarks selftest (selftest-20270101)

- Date (UTC): 2027-01-01T11:17:55.761Z
- Commit: d06e1421859d7395725dc03d64b869178ee40c21
- Machine: 13th Gen Intel(R) Core(TM) i5-13600KF, 32 GiB RAM, win32 10.0.22631 x64
- GPU: not used (CPU microbenchmarks)
- Toolchain: b8g-clang (Awesome OS B8G CXX Accelerator, LLVM Clang 22.1.3 compatible)
- Command: `build/b8g_bench_selftest.exe --json`
- Trials: 5, reported as median / min / max of per-trial ns per operation

## Results

| Benchmark | Iterations | Median ns/op | Min ns/op | Max ns/op | Ops/sec (median) |
| :--- | ---: | ---: | ---: | ---: | ---: |
| `b8g_fnv1a_64_256b` | 131072 | 166.788 | 164.522 | 167.827 | 5995645 |
| `b8g_memcpy_4k` | 2097152 | 14.354 | 14.151 | 14.380 | 69668426 |
| `b8g_ring_64b_step` | 67108864 | 0.360 | 0.356 | 0.362 | 2781483981 |

## Caveats

- Microbenchmarks on a shared machine; run-to-run noise is visible in the min/max columns.
- Compilers may optimize the tiny loops aggressively. `b8g_ring_64b_step` in particular is close to one cycle per step, so treat it as a regression canary, not an absolute figure.
- The FNV-1a implementation is checked against published test vectors before timing starts.

## Flags changed by this receipt

- `isNativeBenchVerified`: false -> true (only meaningful for the machine above)
