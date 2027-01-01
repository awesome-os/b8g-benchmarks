/* b8g_bench_selftest.c - reference benchmarks and correctness checks for b8g_bench.h.
 * Include b8g_bench.h first (it defines _POSIX_C_SOURCE before system headers). */
#include "b8g_bench.h"

static uint64_t fnv1a_64(const unsigned char *p, size_t n) {
    uint64_t h = 0xcbf29ce484222325ull;
    size_t i;
    for (i = 0; i < n; i++) {
        h ^= p[i];
        h *= 0x100000001b3ull;
    }
    return h;
}

/* ---- b8g_fnv1a_64_256b ---- */
typedef struct {
    unsigned char buf[256];
} fnv_ctx;

static void bench_fnv1a(uint64_t iters, void *vctx) {
    fnv_ctx *c = (fnv_ctx *)vctx;
    uint64_t acc = 0;
    uint64_t i;
    for (i = 0; i < iters; i++) {
        c->buf[0] = (unsigned char)i; /* defeat hoisting */
        acc ^= fnv1a_64(c->buf, sizeof c->buf);
    }
    b8g_keep_u64(acc);
}

/* ---- b8g_memcpy_4k ---- */
typedef struct {
    unsigned char src[4096];
    unsigned char dst[4096];
} copy_ctx;

static void bench_memcpy(uint64_t iters, void *vctx) {
    copy_ctx *c = (copy_ctx *)vctx;
    uint64_t i;
    for (i = 0; i < iters; i++) {
        c->src[i & 4095u] = (unsigned char)i;
        memcpy(c->dst, c->src, sizeof c->dst);
        b8g_keep_ptr(&c->dst[(i * 7u) & 4095u]);
    }
}

/* ---- b8g_ring_64b_step ---- */
typedef struct {
    uint64_t slot[64];
} ring_ctx;

static void bench_ring(uint64_t iters, void *vctx) {
    ring_ctx *c = (ring_ctx *)vctx;
    uint64_t head = 32;
    uint64_t tail = 0;
    uint64_t x = 1;
    uint64_t i;
    for (i = 0; i < iters; i++) {
        c->slot[head & 63u] = x;
        head++;
        x += c->slot[tail & 63u] + i;
        tail++;
    }
    b8g_keep_u64(x);
}

static int selftest_vectors(void) {
    /* Published FNV-1a 64-bit test vectors. */
    if (fnv1a_64((const unsigned char *)"a", 1) != 0xaf63dc4c8601ec8cull) return 0;
    if (fnv1a_64((const unsigned char *)"foobar", 6) != 0x85944171f73967e8ull) return 0;
    if (fnv1a_64((const unsigned char *)"", 0) != 0xcbf29ce484222325ull) return 0;
    return 1;
}

int main(int argc, char **argv) {
    static fnv_ctx fctx;
    static copy_ctx cctx;
    static ring_ctx rctx;
    size_t i;
    b8g_bench_case cases[3];

    if (!selftest_vectors()) {
        fprintf(stderr, "b8g_bench_selftest: FNV-1a test vectors failed\n");
        return 3;
    }
    for (i = 0; i < sizeof fctx.buf; i++) fctx.buf[i] = (unsigned char)(i * 31u + 7u);
    for (i = 0; i < sizeof cctx.src; i++) cctx.src[i] = (unsigned char)(i * 13u + 5u);

    cases[0].name = "b8g_fnv1a_64_256b";
    cases[0].fn = bench_fnv1a;
    cases[0].ctx = &fctx;
    cases[1].name = "b8g_memcpy_4k";
    cases[1].fn = bench_memcpy;
    cases[1].ctx = &cctx;
    cases[2].name = "b8g_ring_64b_step";
    cases[2].fn = bench_ring;
    cases[2].ctx = &rctx;
    return b8g_bench_run_all(cases, 3, argc, argv);
}
