import pathlib
s=pathlib.Path("docs/evidence/issue-206/raw/probe-batch163.c").read_text()
# retitle fixtures like prior batches (titles/srcs renumbered 163/285 -> 164/286)
s=s.replace("page-idnatcntb","page-idnatb2").replace("chrome-idnatcntb","chrome-idnatb2")
s=s.replace("page285.png","page286.png").replace("page2-285.png","page2-286.png").replace("chrome285.png","chrome286.png")
s=s.replace("probe-batch163.c","probe-batch164.c")
# prepend predicted header; drop the inherited batch163 header block (keep its trailing history is fine, but be clear)
header = """// probe-batch164.c -- id+natural decoded-bytes discriminator (batch 164)
// Predicted op286 = decoded bytes (dec_w*dec_h*4) of records with img_id!=0 && nat_w!=0 && nat_h!=0
// (ANY failed, NO dec-nonzero gate):
// fresh 0/0; adopted 160/0; failed 244/0; img0 160/0; nat0x5 160/0; nat5x0 160/0; dec0x9 160/0; dec3x0 160/0;
// restamp-failed 160/0; chrome 160/48; reset 0/48; reload 0/48.
// Partition op278+op240==op286 EVERY stamp (op278 unfailed attested pin, op240 failed attested pin).
// Attested preds: op278 after-adopted 160, after-img0 160, after-nat-zero 160, after-dec-zero 160 (zero term),
//   after-restamp-failed 0, chrome 0; op240 after-failed 84, after-img0 0, after-nat-zero 0, after-dec-zero 0 (zero term),
//   after-restamp-failed 160, chrome 48. op244 (batch163 predecessor, nat bytes on same gate): 800/900/836/800/800/900/900/chrome64.
// (throwaway, preserved as evidence; not a judge).
"""
# strip leading comment lines of old probe up to first #include, replace with header
i=s.index("#include <stdint.h>")
s=header+s[i:]
# extend show(): add 278? and 286? columns (and keep 285 pinned predecessor)
s=s.replace("285?=%llu\\n\"","285?=%llu 278?=%llu 286?=%llu\\n\"")
s=s.replace("""    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0));""",
"""    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(278,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0));""")
s=s.replace("""    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0));""",
"""    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(278,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0));""")
# capstone: add op286 + op278 + op240 + op285 explicitly
s=s.replace('printf("unknown op285=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(285,9u,0,0,0));',
'printf("unknown op285=%llu op286=%llu op278=%llu op240=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(285,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(286,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(278,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(240,9u,0,0,0));')
s=s.replace('printf("capstone op285 page=%llu chrome=%llu',
'printf("capstone op286 page=%llu chrome=%llu op278 page=%llu chrome=%llu op240 page=%llu chrome=%llu op285 page=%llu chrome=%llu')
s=s.replace("""    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0),""",
"""    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(278,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(278,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(240,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(285,DOC_CHROME,0,0,0),""")
assert s.count("286?=")==2, s.count("286?=")
assert s.count("hokka_doc_state_op(286,DOC_PAGE")==2
pathlib.Path("docs/evidence/issue-206/raw/probe-batch164.c").write_text(s)
print("wrote probe-batch164.c", len(s))
