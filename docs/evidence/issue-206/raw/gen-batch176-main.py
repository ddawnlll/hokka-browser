#!/usr/bin/env python3
"""Stage 2: replace main() of owndecc-derived stage1 with owndecnat legs (batch 176).

Op 298 values from probe-batch176.log:
 fresh 0/0; adopted 800; +owned-failed 900; +bg stamp 900 (295=36,280=936);
 bg decw0/dech0 -> 900 (280=900); bg natw0 -> 900 (295=0,280=900); restored 900;
 owned natw0 -> 100 (280=136,297=2,292=100); owned decw0 -> 100 (280=136,297=1,292=900);
 owned dech0 -> 100; restored 900; chrome 64 (295=72,280=136,297=1);
 reset page 0/chrome 64; reload 0.
"""
import pathlib

s = pathlib.Path("/tmp/owndecnat_stage1.c").read_text()
head, _, _ = s.partition("int main(int argc, char **argv) {")
assert "int main" not in head

main = r'''int main(int argc, char **argv) {
    goose_init(argc, argv);

    (void)hokka_doc_select(DOC_PAGE);
    (void)legacy_load(kPageHtml, 800.0f);
    (void)hokka_doc_select(DOC_CHROME);
    (void)legacy_load(kChromeHtml, 1024.0f);
    (void)hokka_doc_select(DOC_PAGE);

    const uint64_t page_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0);
    const uint64_t chrome_nodes0 = hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0);

    // 1. Fresh loads: op 298 0/0 (no record at decoded dims), op 280 0/0,
    //    op 295 0/0, op 288 1/1, op 291 2/1, op 118 NONE on bg only.
    {
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "fresh loads: op 298 page 0 / chrome 0 (no decoded dims yet), op 280 pinned 0/0, partition 0+0==0");
        check(hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 1, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 0, 0, 0) != NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 0,
              "fresh loads: op 118 NONE_U32 on background records only (page idx2, chrome idx1); op 211 0");
        check(hokka_doc_state_op(DOC_LEDGER_CORE, DOC_PAGE, 0, 0, 0) == PAGE_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_CORE, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_PAGE, 0, 0, 0) ==
                  PAGE_CORE_FRESH + CHROME_CORE_FRESH &&
              hokka_doc_state_op(DOC_LEDGER_TOTAL, DOC_CHROME, 0, 0, 0) == CHROME_CORE_FRESH,
              "fresh loads: op 19 fuses the probe cores exactly (3085/1495)");
    }

    // 2. Selection independence.
    {
        (void)hokka_doc_select(DOC_CHROME);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 298 identical from chrome selection (fresh figures)");
        (void)hokka_doc_select(DOC_PAGE);
        check(slice_equals_str(DOC_TEXT_TITLE, DOC_PAGE, kPageTitle) &&
              slice_equals_str(DOC_TEXT_TITLE, DOC_CHROME, kChromeTitle) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0,
              "op 298 identical from page selection (selection-independent)");
    }

    // 3. Owned adopted stamp: op 298 climbs to 800, op 280 to 800, op 295 holds 0.
    {
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 160 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 800 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "page idx0 owned adopted img7 nat20x10 dec5x8: op 298 page 800, op 280 pinned 800, partition 800+0==800");
    }

    // 4. Owned failed stamp: op 298 climbs to 900 (NO failed term), op 280 to 900.
    {
        stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "page idx1 owned failed img9 nat5x5 dec3x7: op 298 page 900 (failed record still weighs here), op 280 pinned 900, op 211 pinned 1");
    }

    // 5. Background stamp (failed, img 0): op 298 holds 900 (bg never weighs
    //    here), op 295 climbs to 36, op 280 to 936, op 289/290 climb.
    {
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 268 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "page idx2 bg failed img0 nat9x1 dec2x3: op 298 page 900 still (ownerless record never weighs here), op 280 pinned 936, partition 900+36==936");
    }

    // 6. Pinning restamps: owned img0 (holds), bg adopted img77 (holds),
    //    bg dec_w 0 (holds; op 295 falls), bg dec_h 0 (holds), bg nat_w 0
    //    (holds; op 295 charges zero beside it), restored, owned nat_w 0
    //    (falls to the 100 term beside op 292), owned dec_w 0 (falls to 100
    //    beside op 280), owned dec_h 0 (holds at 100), owned restored.
    {
        stamp_image(DOC_PAGE, 1, 1, 0, 5, 5, 3, 7);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 936,
              "page idx1 restamped img0: op 298 page 900 still (img_id stamps move nothing here), partition 900+36==936");
        stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 936,
              "page idx2 bg adopted img77 not-failed: op 298 page 900 still (adopted bg record still never weighs here), partition 900+36==936");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat9x1 dec0x3: op 298 page 900 still (bg dec gate drops only op 295), op 288 pinned 1, partition 900+0==900");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "page idx2 bg failed img0 nat9x1 dec2x0: op 298 page 900 still (bg dec_h gate moves only op 295), partition 900+0==900");
        stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 900,
              "page idx2 bg failed img0 nat0x1 dec2x3: op 298 page 900 still (bg nat stamps move nothing here), partition 900+0==900");
        stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36,
              "page idx2 bg restored nat9x1 dec2x3: op 298 page 900 still, op 289 pinned 36");
        stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_PAGE, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "page idx0 owned img7 nat0x10 dec5x8: op 298 page 100 (owned record charges its zero term here; op 297 holds at 2 beside it)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 0, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 36 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 84 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 108 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 136,
              "page idx0 owned img7 nat20x10 dec0x8: op 298 page 100 (dec gate drops the owned record's 800 here), partition 100+36==136");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 100 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_PAGE),
              "page idx0 owned img7 nat20x10 dec5x0: op 298 page 100 still (dec_h gate drops beside op 280)");
        stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 936 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 244,
              "page idx0 owned restored nat20x10 dec5x8: op 298 page 900 restored, op 292/293 pinned 900/244");
    }

    // 7. Chrome stamps: owned failed + bg not-failed.
    {
        stamp_image(DOC_CHROME, 0, 1, 11, 4, 4, 2, 6);
        stamp_image(DOC_CHROME, 1, 0, 0, 6, 3, 2, 1);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 900 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_BG_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 72 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_BG_DEC_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 56 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_N, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_COUNT, DOC_CHROME, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_CHROME) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) ==
                  hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0),
              "chrome idx0 failed img11 nat4x4 dec2x6 + idx1 bg not-failed img0 nat6x3 dec2x1: op 298 chrome 64 / page 900 still, partition 64+72==136 chrome / 900+36==936 page");
        check(hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 136 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) ==
                  owned_dec_nat_scan(DOC_CHROME),
              "chrome stamps: op 280 pinned 136, op 118 NONE_U32 on chrome idx1 still");
    }

    // 8. Out-of-range stamp moves nothing; far args ignored.
    {
        stamp_image(DOC_PAGE, 99, 1, 3, 8, 8, 8, 8);
        const uint64_t page_own_dec_nat = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_own_dec_nat = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(page_own_dec_nat == 900 && chrome_own_dec_nat == 64 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == page_own_dec_nat &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 4242u, 7u, 99ULL) == chrome_own_dec_nat &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_UNKNOWN, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 4242u, 7u, 99ULL) == 936,
              "out-of-range stamp moves nothing; op 298 ignores arg1/arg2/arg_bytes (900/64); unknown doc answers 0");
    }

    // 9. Lifecycle: routed reset clears page only; reload restamps fresh.
    {
        check(hokka_doc_lifecycle_op(LIFE_RESET, DOC_PAGE, 0, 0, 0) == 1,
              "routed reset of page document returns 1 (setup)");
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_CHROME, 0, 0, 0) == 2 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_CHROME, 1, 0, 0) == NONE_U32_WORD,
              "page reset: op 298 page 0 (records cleared outright), chrome 64 still; closed-document op 118 answers 0 not NONE_U32");
        (void)hokka_doc_select(DOC_PAGE);
        (void)legacy_load(kPageHtml, 800.0f);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == 64 &&
              hokka_doc_state_op(DOC_IMAGE_BG_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_DECGATED_NAT_BYTES, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_COUNT, DOC_PAGE, 0, 0, 0) == 3 &&
              hokka_doc_state_op(DOC_IMAGE_DOM_DENSE, DOC_PAGE, 2, 0, 0) == NONE_U32_WORD &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) +
                  bg_dec_nat_scan(DOC_PAGE) == 0,
              "page reload: op 298 page 0 restored (records re-registered unstamped at load), partition 0+0==0");
    }

    // 10. Pure-read control.
    {
        const uint64_t page_now = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        const uint64_t chrome_now = hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0);
        (void)hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0);
        check(hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_PAGE, 0, 0, 0) == page_now &&
              hokka_doc_state_op(DOC_IMAGE_OWNED_DEC_NAT_BYTES, DOC_CHROME, 0, 0, 0) == chrome_now &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_PAGE, 0, 0, 0) != 0 &&
              hokka_doc_state_op(DOC_NODE_COUNT, DOC_CHROME, 0, 0, 0) != 0 &&
              page_nodes0 != 0 && chrome_nodes0 != 0,
              "pure-read control: repeated op 298 reads move nothing");
    }

    printf("RESULT %s\n", g_fail ? "FAIL" : "PASS");
    return g_fail ? 1 : 0;
}
'''

out = head + main
pathlib.Path("judges/multidoc/owndecnat_route_doc_test.c").write_text(out)
assert "owndecc" not in out and "owndec_count_scan" not in out and "297 page" not in out
assert "DOC_IMAGE_OWNED_DEC_NAT_BYTES" in out
print("judge written, lines:", out.count("\n"))
