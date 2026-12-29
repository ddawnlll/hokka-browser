#!/usr/bin/env python3
"""Batch188d: legs 7-10 transposition (chrome stamps, far-args, lifecycle,
pure-read) for ownbothnb judge. Run after gen-batch188c.py. Values from
probe-batch188.log: chrome owned 64 (4x4*4), bg 72 (6x3*4), op254 chrome 136,
op309 chrome 1; far-args (900/64); reset page 0 / chrome 64; reload 0."""
import pathlib

p = pathlib.Path("judges/multidoc/ownbothnb_route_doc_test.c")
s = p.read_text()

def rep(old, new, cnt=1):
    global s
    assert old in s, "MISSING: " + old[:200]
    n = s.count(old)
    assert n == cnt, f"COUNT {n} != {cnt} for: " + old[:160]
    s = s.replace(old, new, cnt)

# =========================================================================
# Leg 7 (chrome stamps): owned count 1 -> bytes 64; partition parent 254.
# =========================================================================
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_CHROME) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 3,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 309 chrome 1 / page 2 still, partition 1+1==2 chrome / 2+1==3 page");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_CHROME),
              "chrome stamps: op 253 pinned 2, op 118 NONE_U32 on chrome idx1 still");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_CHROME) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 936,
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 310 chrome 64 / page 900 still, partition 64+72==136 chrome / 900+36==936 page");
        check(hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_both_natbytes_scan(DOC_CHROME),
              "chrome stamps: op 254 pinned 136, op 118 NONE_U32 on chrome idx1 still");""")

# =========================================================================
# Leg 8 (far-args): figures (900/64); parent op254 far-args 936.
# =========================================================================
rep("""        const uint64_t page_own_both = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_both = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(page_own_both == 2 && chrome_own_both == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_both &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_both &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 4242u, 7u, 99ULL) == 3,
              "out-of-range stamp moves nothing; op 309 ignores arg1/arg2/arg_bytes (2/1); unknown doc answers 0");""",
"""        const uint64_t page_own_both = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_both = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_own_both == 900 && chrome_own_both == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_both &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_both &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 936,
              "out-of-range stamp moves nothing; op 310 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0");""")

# =========================================================================
# Leg 9 (lifecycle): reset page 0 / chrome 1(count)->64(bytes); reload 0.
# =========================================================================
rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 309 page 0 (records cleared outright), chrome 1 still; closed-document op 118 answers 0 not NONE_U32");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 310 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32");""")

rep("""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 0,
              "page reload: op 309 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""",
"""        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_TOTAL_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_both_natbytes_scan(DOC_PAGE) == 0,
              "page reload: op 310 page 0 restored (records re-registered unstamped at load), partition 0+0==0");""")

# =========================================================================
# Leg 10 (pure-read control): rename op.
# =========================================================================
rep("""        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_COUNT, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 309 reads move nothing");""",
"""        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_BOTH_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 310 reads move nothing");""")

# ---- residual: any remaining target-count identifier in leg bodies must be
# an intentional 309 companion pin. List them for the record.
left = [ln for ln in s.splitlines() if "DOC_IMAGE_OWNED_BOTH_COUNT" in ln]
print("remaining OWNED_BOTH_COUNT lines:", len(left))
for ln in left:
    print("  ", ln.strip())
left309 = [ln for ln in s.splitlines() if "op 309" in ln]
print("remaining 'op 309' prose lines:", len(left309))
for ln in left309:
    print("  ", ln.strip()[:160])

p.write_text(s)
print("gen-batch188d phase C done")
