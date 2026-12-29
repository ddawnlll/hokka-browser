#!/usr/bin/env python3
"""Fix judge228: transposition leftovers.
- Target define must be FAILED_BG_ID_DEC_BYTES 350u (the 349->350 text sweep
  rewrote the define value; restore 349 to the natural companion).
- Two partition texts skipped in gen (adopted-again 36==36+0, chrome adopted
  72==72+0) -> decoded 24==24+0 / 8==8+0.
- Body comment/text op 349 references that mean the TARGET become op 350
  (selection-identity checks, sec6/sec8/sec10/sec11 comments, pure-read control).
- sec9 restored leg: FAILED_BG_ID_BOTH_COUNT (op330) at nat9x1 dec2x3 failed
  actually counts 1 (gen wrote ==0 by analogy error; op330 counts failed bg
  id+both records -- at restored dims it is 1). Fix to ==1.
"""
import pathlib
p = pathlib.Path("judges/multidoc/fbgiddecb_route_doc_test.c")
s = p.read_text()
fixes = [
 ("// Batch-227 failed background img_id-gated natural bytes (natural companion).\n#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u\n// Batch-228 FAILED BACKGROUND img_id-gated DECODED BYTES (no dims term).\n#define DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 349u\n",
  "// Batch-227 failed background img_id-gated natural bytes (natural companion).\n#define DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u\n// Batch-228 FAILED BACKGROUND img_id-gated DECODED BYTES (no dims term).\n#define DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u\n"),
 ("page idx2 bg adopted img77 again: op 350 page 0 still (failed gate drops the adopted bg record here; op 346 charges 36, op 326 weighs 24, op 314 falls to 0, op 331 holds at 0), partition 36==36+0",
  "page idx2 bg adopted img77 again: op 350 page 0 still (failed gate drops the adopted bg record here; op 347 charges 24, op 326 weighs 24, op 314 falls to 0, op 332 holds at 0), partition 24==24+0"),
 ("chrome idx1 bg adopted img5 nat6x3 dec2x1: op 350 chrome 0 still (failed gate drops the adopted bg record here; op 346 chrome charges 72, op 325 chrome charges 72, op 326 weighs 8, op 331 falls to 0), partition 72==72+0 chrome",
  "chrome idx1 bg adopted img5 nat6x3 dec2x1: op 350 chrome 0 still (failed gate drops the adopted bg record here; op 347 chrome charges 8, op 326 chrome charges 8, op 326 weighs 8, op 332 falls to 0), partition 8==8+0 chrome"),
 ("\"op 349 identical from chrome selection (fresh figures)\"",
  "\"op 350 identical from chrome selection (fresh figures)\""),
 ("\"op 349 identical from page selection (selection-independent)\"",
  "\"op 350 identical from page selection (selection-independent)\""),
 ("    // 6. Pinning restamps: bg adopted img77 (op 349 holds at 0 -",
  "    // 6. Pinning restamps: bg adopted img77 (op 350 holds at 0 -"),
 ("    //    (op 349 chrome 72 - the failed bg record with img_id charges here;",
  "    //    (op 350 chrome 8 - the failed bg record with img_id charges here;"),
 ("    //    op 332 weighs 8 beside it), then bg adopted (op 349 falls to 0).",
  "    //    op 332 weighs 8 beside it), then bg adopted (op 350 falls to 0)."),
 ("    //    (op 349 page 0 / chrome 0).",
  "    //    (op 350 page 0 / chrome 0)."),
 ("    //    fresh (op 349 page 0 -> 0 -> 0; chrome 0).",
  "    //    fresh (op 350 page 0 -> 0 -> 0; chrome 0)."),
 ("    // 11. Pure-read control (op 349 reads move nothing).",
  "    // 11. Pure-read control (op 350 reads move nothing)."),
 ("\"pure-read control: repeated op 349 reads move nothing\"",
  "\"pure-read control: repeated op 350 reads move nothing\""),
 ("\"page reset: op 349 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32\"",
  "\"page reset: op 350 page 0 (records cleared outright), chrome 0 still; closed-document op 118 answers 0 not NONE_U32\""),
 ("\"page reload: op 349 page 0 restored (records re-registered unstamped at load), partition 0==0+0\"",
  "\"page reload: op 350 page 0 restored (records re-registered unstamped at load), partition 0==0+0\""),
 ("\"out-of-range stamp moves nothing; op 349 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0\"",
  "\"out-of-range stamp moves nothing; op 350 ignores arg1/arg2/arg_bytes (0/0); unknown doc answers 0\""),
]
for a, b in fixes:
    if a in s:
        s = s.replace(a, b, 1)
    else:
        print("SKIP:", a[:100])
# sec9 restored leg op330 ==0 -> ==1 (only occurrence with DEC_BYTES target on preceding line)
old = """        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 0 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) =="""
new = """        stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);
        check(hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24 &&
              hokka_doc_state_op(DOC_IMAGE_FAILED_BG_ID_BOTH_COUNT, DOC_PAGE, 0, 0, 0) == 1 &&
              hokka_doc_state_op(DOC_IMAGE_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) =="""
assert s.count(old) == 1, s.count(old)
s = s.replace(old, new)
p.write_text(s)
print("defines 349/350:", "DOC_IMAGE_FAILED_BG_ID_NAT_BYTES 349u" in s, "DOC_IMAGE_FAILED_BG_ID_DEC_BYTES 350u" in s)
print("target page==24:", s.count("DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 24"))
print("target chrome==8:", s.count("DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 8"))
print("target ==36/==72 leftovers:", s.count("DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_PAGE, 0, 0, 0) == 36"),
      s.count("DOC_IMAGE_FAILED_BG_ID_DEC_BYTES, DOC_CHROME, 0, 0, 0) == 72"))
print("dec scans:", s.count("failed_bg_id_nogate_dec_scan"), s.count("bg_id_nogate_dec_scan"))
print("stale nat scans:", s.count("_nogate_nat_scan"))
