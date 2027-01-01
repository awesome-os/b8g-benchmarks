/* b8g_bench.h - header-only microbenchmark harness, strict ISO C11.
 *
 * Replaces google_benchmark for B8G / Awesome-OS projects.
 *
 * Usage:
 *   - Include this header BEFORE any other system header in your translation unit
 *     (it defines _POSIX_C_SOURCE on POSIX platforms for clock_gettime).
 *   - Define benchmark functions: void fn(uint64_t iters, void *ctx).
 *     Consume results with b8g_keep_u64() / b8g_keep_ptr() so the optimizer cannot delete the work.
 *   - Call b8g_bench_run_all(cases, count, argc, argv) from main.
 *
 * Options: --json  --iters <N>  --trials <T>
 */
#ifndef B8G_BENCH_H
#define B8G_BENCH_H

#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 200809L
#endif

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#define B8G_BENCH_SCHEMA "awesome-os/b8g-bench/v1"
#define B8G_BENCH_MAX_TRIALS 64
#define B8G_BENCH_DEFAULT_TRIALS 5
#define B8G_BENCH_CALIBRATE_NS 20000000ull /* 20 ms */
#define B8G_BENCH_MAX_ITERS (1ull << 34)

typedef void (*b8g_bench_fn)(uint64_t iters, void *ctx);

typedef struct {
    const char *name;
    b8g_bench_fn fn;
    void *ctx;
} b8g_bench_case;

/* ---- clock ---- */

static inline uint64_t b8g_now_ns(void) {
#if defined(_WIN32)
    LARGE_INTEGER f;
    LARGE_INTEGER c;
    uint64_t freq;
    uint64_t cnt;
    QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&c);
    freq = (uint64_t)f.QuadPart;
    cnt = (uint64_t)c.QuadPart;
    return (cnt / freq) * 1000000000ull + (cnt % freq) * 1000000000ull / freq;
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (uint64_t)ts.tv_sec * 1000000000ull + (uint64_t)ts.tv_nsec;
#endif
}

/* ---- optimizer barriers (pure C11: volatile accesses are observable behavior) ---- */

static volatile uint64_t b8g_sink_u64_;

static inline void b8g_keep_u64(uint64_t v) {
    b8g_sink_u64_ = b8g_sink_u64_ ^ v;
}

static inline void b8g_keep_ptr(const void *p) {
    b8g_keep_u64((uint64_t) * (const volatile unsigned char *)p);
}

/* ---- runner ---- */

static inline double b8g_run_trial_(const b8g_bench_case *c, uint64_t iters) {
    uint64_t t0 = b8g_now_ns();
    c->fn(iters, c->ctx);
    uint64_t t1 = b8g_now_ns();
    return (double)(t1 - t0) / (double)iters;
}

static inline uint64_t b8g_calibrate_(const b8g_bench_case *c) {
    uint64_t iters = 1024;
    for (;;) {
        uint64_t t0 = b8g_now_ns();
        c->fn(iters, c->ctx);
        uint64_t dt = b8g_now_ns() - t0;
        if (dt >= B8G_BENCH_CALIBRATE_NS || iters >= B8G_BENCH_MAX_ITERS) return iters;
        iters *= 2;
    }
}

static inline void b8g_sort_(double *a, int n) {
    int i;
    int j;
    for (i = 1; i < n; i++) {
        double v = a[i];
        for (j = i - 1; j >= 0 && a[j] > v; j--) a[j + 1] = a[j];
        a[j + 1] = v;
    }
}

static inline void b8g_json_str_(const char *s) {
    putchar('"');
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') putchar('\\');
        putchar(*s);
    }
    putchar('"');
}

typedef struct {
    uint64_t iters;
    double median;
    double min;
    double max;
    int ok;
} b8g_bench_result_;

/* Returns 0 when every benchmark produced finite, positive timings; 1 otherwise; 2 on usage error. */
static inline int b8g_bench_run_all(const b8g_bench_case *cases, size_t count, int argc, char **argv) {
    int json = 0;
    int trials = B8G_BENCH_DEFAULT_TRIALS;
    uint64_t fixed_iters = 0;
    int all_ok = 1;
    size_t k;
    int a;
    b8g_bench_result_ results[64];

    if (count > 64) {
        fprintf(stderr, "b8g_bench: at most 64 cases supported\n");
        return 2;
    }
    for (a = 1; a < argc; a++) {
        if (strcmp(argv[a], "--json") == 0) {
            json = 1;
        } else if (strcmp(argv[a], "--iters") == 0 && a + 1 < argc) {
            fixed_iters = strtoull(argv[++a], NULL, 10);
        } else if (strcmp(argv[a], "--trials") == 0 && a + 1 < argc) {
            trials = atoi(argv[++a]);
        } else {
            fprintf(stderr, "usage: %s [--json] [--iters N] [--trials T]\n", argv[0]);
            return 2;
        }
    }
    if (trials < 1 || trials > B8G_BENCH_MAX_TRIALS) {
        fprintf(stderr, "b8g_bench: --trials must be 1..%d\n", B8G_BENCH_MAX_TRIALS);
        return 2;
    }

    for (k = 0; k < count; k++) {
        double samples[B8G_BENCH_MAX_TRIALS];
        int t;
        uint64_t iters = fixed_iters ? fixed_iters : b8g_calibrate_(&cases[k]);
        b8g_bench_result_ *r = &results[k];
        for (t = 0; t < trials; t++) samples[t] = b8g_run_trial_(&cases[k], iters);
        b8g_sort_(samples, trials);
        r->iters = iters;
        r->median = samples[trials / 2];
        r->min = samples[0];
        r->max = samples[trials - 1];
        r->ok = isfinite(r->median) && r->median > 0.0;
        if (!r->ok) all_ok = 0;
    }

    if (json) {
        printf("{\"schema\":\"%s\",\"ok\":%s,\"trials\":%d,\"results\":[", B8G_BENCH_SCHEMA, all_ok ? "true" : "false", trials);
        for (k = 0; k < count; k++) {
            const b8g_bench_result_ *r = &results[k];
            if (k) putchar(',');
            printf("{\"name\":");
            b8g_json_str_(cases[k].name);
            printf(",\"iters\":%llu,\"ns_per_op_median\":%.3f,\"ns_per_op_min\":%.3f,\"ns_per_op_max\":%.3f,\"ops_per_sec\":%.1f}",
                   (unsigned long long)r->iters, r->median, r->min, r->max, r->median > 0.0 ? 1e9 / r->median : 0.0);
        }
        printf("]}\n");
    } else {
        printf("%-28s %12s %14s %14s %14s %16s\n", "benchmark", "iters", "median ns/op", "min ns/op", "max ns/op", "ops/sec");
        for (k = 0; k < count; k++) {
            const b8g_bench_result_ *r = &results[k];
            printf("%-28s %12llu %14.3f %14.3f %14.3f %16.1f\n", cases[k].name, (unsigned long long)r->iters, r->median, r->min, r->max,
                   r->median > 0.0 ? 1e9 / r->median : 0.0);
        }
        printf("%s (%d trials, median of trials)\n", all_ok ? "OK" : "FAILED", trials);
    }
    return all_ok ? 0 : 1;
}

#endif /* B8G_BENCH_H */
