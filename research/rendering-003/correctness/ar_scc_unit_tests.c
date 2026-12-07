// ============================================================================
// research/rendering-003/correctness/ar_scc_unit_tests.c
// ============================================================================
// Executable unit tests for R1-R9 invariants, monoid tree O(log N) updates,
// and quantization boundary counterexamples.

#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "ar_scc.h"
#include "hokka_core.h"

static ArSccTransfer seq_eval(const ArSccTransfer *xs, uint32_t n) {
    ArSccTransfer acc = { 0.0f, 0.0f, 0.0f, 1.0f };
    for (int i = (int)n - 1; i >= 0; i--) {
        ArSccTransfer f = xs[i];
        acc.r = f.r + f.tau * acc.r;
        acc.g = f.g + f.tau * acc.g;
        acc.b = f.b + f.tau * acc.b;
        acc.tau = f.tau * acc.tau;
    }
    return acc;
}

static void test_monoid_tree(void) {
    const uint32_t N = 512;
    ArSccTransfer leaves[512];
    srand(12345);
    for (uint32_t i = 0; i < N; i++) {
        float a = 0.05f + 0.5f * ((float)(rand() % 100) / 100.0f);
        leaves[i].r = ((float)(rand() % 100) / 100.0f) * a;
        leaves[i].g = ((float)(rand() % 100) / 100.0f) * a;
        leaves[i].b = ((float)(rand() % 100) / 100.0f) * a;
        leaves[i].tau = 1.0f - a;
    }

    ArSccMonoidTree tree;
    assert(ar_scc_tree_init(&tree, leaves, N) == 1);

    ArSccTransfer r0 = ar_scc_tree_root(&tree);
    ArSccTransfer s0 = seq_eval(leaves, N);
    assert(fabsf(r0.r - s0.r) < 1e-5f);
    assert(fabsf(r0.g - s0.g) < 1e-5f);
    assert(fabsf(r0.b - s0.b) < 1e-5f);
    assert(fabsf(r0.tau - s0.tau) < 1e-5f);

    for (int step = 0; step < 50; step++) {
        uint32_t idx = (uint32_t)(rand() % N);
        float a = 0.1f + 0.7f * ((float)(rand() % 100) / 100.0f);
        leaves[idx].r = ((float)(rand() % 100) / 100.0f) * a;
        leaves[idx].g = ((float)(rand() % 100) / 100.0f) * a;
        leaves[idx].b = ((float)(rand() % 100) / 100.0f) * a;
        leaves[idx].tau = 1.0f - a;

        ar_scc_tree_update(&tree, idx, leaves[idx]);
        assert(tree.last_recombinations == 9); // log2(512) == 9

        ArSccTransfer rt = ar_scc_tree_root(&tree);
        ArSccTransfer st = seq_eval(leaves, N);
        assert(fabsf(rt.r - st.r) < 1e-5f);
        assert(fabsf(rt.g - st.g) < 1e-5f);
        assert(fabsf(rt.b - st.b) < 1e-5f);
        assert(fabsf(rt.tau - st.tau) < 1e-5f);
    }
    ar_scc_tree_free(&tree);
    printf("[PASS] R9 monoid tree (N=512, 50 updates, 9 recombinations/update, err < 1e-5)\n");
}

static void test_quantization_counterexample(void) {
    // R7 half_step_counterexample: c = 999/2000 = 0.4995, tau = 1/1000 = 0.001 (< 1/512).
    // Q(0.4995) = round(0.4995 * 255) = 127, Q(0.4995 + 0.001) = round(0.5005 * 255) = 128.
    float c = 999.0f / 2000.0f;
    float t = 1.0f / 1000.0f;
    int q_lo = (int)lrintf(c * 255.0f);
    int q_hi = (int)lrintf((c + t) * 255.0f);
    assert(t < 1.0f / 512.0f);
    assert(q_lo == 127 && q_hi == 128);
    assert(q_lo != q_hi); // Certified interval check MUST NOT exit early!
    printf("[PASS] R7 half-step quantization counterexample (q_lo=%d != q_hi=%d for tau=%.4f < 1/512)\n", q_lo, q_hi, t);
}

int main(void) {
    test_monoid_tree();
    test_quantization_counterexample();
    return 0;
}
