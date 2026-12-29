#!/usr/bin/env python3
"""Fix2 batch229: per-stamp target literals for op351 (page doc0) + chrome + sec8/9/10.
Values from derive-batch229-failedowncount.py (70 rows 0 bad).
Stamp -> op351 page value:
 fresh 0; idx0 adopted 0; idx1 failed img9 1; idx2 bg failed img0 1;
 bg adopted img77 1; bg adopted img0 1; bg adopted img77 again 1;
 bg failed img77 1; bg failed img0(b) 1; bg decw0/dech0/natw0/nath0 img0 1;
 bg restored failed 1; idx0 dec0-failed 2; idx0 dech0-adopted 1; idx0 restored 1;
 idx0 natw0-failed 2; idx0 nath0-adopted 1; idx0 restored2 1;
 idx1 dec0-failed 1; idx1 restored 1; idx1 natw0 1; restored2 1; nath0 1; restored3 1;
 dech0 1; restored4 1; idx0 failed img7 2; idx0 failed img0 1; restored3 1;
 chrome failed+bgfailed 1 (chrome); chrome bg adopted 1 (chrome);
 sec8 (after chrome adopted) page 1 / chrome 1;
 sec9: bg adopted dec0 1; restored 1; idx0 adopted dec0 1; bg natw0 1; nath0 1;
 restored(both) 1; bg failed dec0 1; natw0 1; restored 1; adopted again 1;
 reset page 0 / chrome 1; reload page 0.
"""
import pathlib
ROOT = pathlib.Path.cwd()
P = ROOT / "judges/multidoc/fownidcnt_route_doc_test.c"
s = P.read_text()
T = "DOC_IMAGE_FAILED_OWNED_ID_COUNT"

def setlit(stamp_snip, newval, doc="DOC_PAGE", chrome_only=False):
    """Replace first target literal after stamp_snip occurrence."""
    global s
    idx = s.find(stamp_snip)
    if idx < 0: print("STAMP MISS", stamp_snip[:60]); return
    pat = f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) =="
    j = s.find(pat, idx)
    if j < 0: print("LIT MISS", stamp_snip[:60]); return
    k = s.find("&&", j)
    seg = s[j:k]
    import re
    m = re.search(r"==\s*\d+", seg)
    if not m: print("NOLIT", stamp_snip[:60], seg[:80]); return
    s = s[:j] + seg[:m.start()] + f"== {newval}" + seg[m.end():] + s[k:]

# sec4 idx1 failed img9 -> 1 (first check after stamp)
setlit("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1)
# sec5 idx2 bg failed img0 -> page 1 (target check first ==0)
setlit("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);\n        check", 1)
# sec6 sequence in order:
seq = [
 ("stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 1),
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 1),  # restored-failed (2nd occurrence after prior edits: setlit finds first; careful)
 ("stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 2),
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 1),
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1),
 ("stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 2),
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 1),
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 1),
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),  # restored (first such after dec0)
 ("stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 1),
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 1),
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 1),
 ("stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 2),
 ("stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 1),
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1),  # restored3 (last)
]
# NOTE duplicate snippets: setlit always finds FIRST occurrence. Handle duplicates
# by searching from previous position instead. Redo with cursor:
s = P.read_text()  # reset, redo cleanly with cursor logic below
cursor = 0
def setlit_at(snippet, newval, doc="DOC_PAGE"):
    global s, cursor
    idx = s.find(snippet, cursor)
    if idx < 0: print("STAMP MISS(cursor)", snippet[:60]); return
    pat = f"hokka_doc_state_op({T}, {doc}, 0, 0, 0) =="
    j = s.find(pat, idx)
    if j < 0: print("LIT MISS", snippet[:60]); return
    k = s.find("&&", j)
    seg = s[j:k]
    import re
    m = re.search(r"==\s*\d+", seg)
    if not m: print("NOLIT", snippet[:60], seg[:80]); return
    s = s[:j] + seg[:m.start()] + f"== {newval}" + seg[m.end():] + s[k:]
    cursor = j + 10

ordered = [
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),          # sec4
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 1),          # sec5 first target check
 ("stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 1),         # bg adopted img77
 ("stamp_image(DOC_PAGE, 2, 0, 0, 9, 1, 2, 3);", 1),          # bg adopted img0
 ("stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 2, 3);", 1),         # bg adopted img77 again
 ("stamp_image(DOC_PAGE, 2, 1, 77, 9, 1, 2, 3);", 1),         # bg failed img77 (already 1)
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 1),          # bg failed img0 re-pin
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 0, 3);", 1),          # decw0
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 0);", 1),          # dech0
 ("stamp_image(DOC_PAGE, 2, 1, 0, 0, 1, 2, 3);", 1),          # natw0
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 0, 2, 3);", 1),          # nath0
 ("stamp_image(DOC_PAGE, 2, 1, 0, 9, 1, 2, 3);", 1),          # restored-failed
 ("stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 0, 8);", 2),        # idx0 dec0-failed
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 0);", 1),        # idx0 dech0-adopted(0->1? derive: after-page-rec0-owned-dech0 doc0 pred=1 yes)
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1),        # idx0 restored (pred 1)
 ("stamp_image(DOC_PAGE, 0, 1, 7, 0, 10, 5, 8);", 2),         # idx0 natw0-failed
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 0, 5, 8);", 1),        # idx0 nath0-adopted
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1),        # idx0 restored2
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 0, 7);", 1),         # idx1 dec0
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),         # idx1 restored
 ("stamp_image(DOC_PAGE, 1, 1, 9, 0, 5, 3, 7);", 1),         # idx1 natw0
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),         # idx1 restored2
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 0, 3, 7);", 1),         # idx1 nath0
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),         # idx1 restored3
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 0);", 1),         # idx1 dech0
 ("stamp_image(DOC_PAGE, 1, 1, 9, 5, 5, 3, 7);", 1),         # idx1 restored4
 ("stamp_image(DOC_PAGE, 0, 1, 7, 20, 10, 5, 8);", 2),        # both-failed img7
 ("stamp_image(DOC_PAGE, 0, 1, 0, 20, 10, 5, 8);", 1),        # failed img0
 ("stamp_image(DOC_PAGE, 0, 0, 7, 20, 10, 5, 8);", 1),        # restored3
]
for snip, val in ordered:
    setlit_at(snip, val)

# Chrome sec7: first chrome target check ==1 already (bg failed) -> owned chrome also 1. OK.
# Second chrome check (bg adopted) target chrome ==0 -> 1. Fix:
cursor = s.find("stamp_image(DOC_CHROME, 1, 0, 5, 6, 3, 2, 1);")
j = s.find(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) ==", cursor)
k = s.find("&&", j); seg = s[j:k]
import re
m = re.search(r"==\s*\d+", seg)
s = s[:j] + seg[:m.start()] + "== 1" + seg[m.end():] + s[k:]

# Sec8 literals: page_bg_id_nogate == 0 -> 1 ; chrome == 0 -> 1
s = s.replace("check(page_bg_id_nogate == 0 && chrome_bg_id_nogate == 0 &&",
              "check(page_bg_id_nogate == 1 && chrome_bg_id_nogate == 1 &&")

# Sec9 target literals: bg stamps all give owned=1 (idx1 failed survives).
# Checks currently: first ==0 ->1; second ==0 ->1; third(idx0 adopted dec0) ==0 ->1;
# natw0 ==0 ->1; nath0 ==0 ->1; restored ==0 ->1; failed dec0 ==1 OK; natw0 ==1 OK;
# restored ==1 OK; adopted again ==0 ->1.
sec9 = s.find('stamp_image(DOC_PAGE, 2, 0, 77, 9, 1, 0, 3);')
head, tail = s[:sec9], s[sec9:]
# within tail up to sec10 marker, replace target == 0 with == 1 (all sec9 page checks)
sec10 = tail.find("// 10. Lifecycle")
sec9body, rest = tail[:sec10], tail[sec10:]
sec9body = sec9body.replace(f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 0 &&",
                            f"hokka_doc_state_op({T}, DOC_PAGE, 0, 0, 0) == 1 &&")
s = head + sec9body + rest

# Sec10 reset: chrome target ==0 -> 1 (chrome failed owned survives page reset)
idx = s.find("page reset: op 348 page 0")
# find chrome check just before that string
j = s.rfind(f"hokka_doc_state_op({T}, DOC_CHROME, 0, 0, 0) ==", 0, idx)
k = s.find("&&", j); seg = s[j:k]
m = re.search(r"==\s*\d+", seg)
s = s[:j] + seg[:m.start()] + "== 1" + seg[m.end():] + s[k:]

P.write_text(s)
print("fix2 done")
