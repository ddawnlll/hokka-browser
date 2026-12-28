import pathlib
s=pathlib.Path("docs/evidence/issue-206/raw/probe-batch164.c").read_text()
s=s.replace("page-idnatb2","page-idnatb3").replace("chrome-idnatb2","chrome-idnatb3")
s=s.replace("page286.png","page287.png").replace("page2-286.png","page2-287.png").replace("chrome286.png","chrome287.png")
s=s.replace("probe-batch164.c","probe-batch165.c")
header = """// probe-batch165.c -- id+natural natural-bytes discriminator (batch 165)
// Predicted op287 = natural bytes (nat_w*nat_h*4) of records with img_id!=0 && nat_w!=0 && nat_h!=0
// (ANY failed, NO dec-nonzero gate):
// fresh 0/0; adopted 800/0; failed 900/0; img0 800/0; nat0x5 800/0; nat5x0 800/0; dec0x9 900/0; dec3x0 900/0;
// restamp-failed 900/0; chrome 900/64; reset 0/64; reload 0/64.
// Partition op274+op242==op287 EVERY stamp (op274 unfailed attested pin, op242 failed attested pin).
// Attested preds: op274 after-adopted 800, after-img0 800, after-nat-zero 800, after-dec-zero 800,
//   after-restamp-failed 0, chrome 0; op242 after-failed 100, after-img0 0, after-nat-zero 0, after-dec-zero 100 (zero-nat term still counts? no: dec-zero record nat 5x5 weighs 100),
//   after-restamp-failed 900, chrome 64. op286 (batch164 predecessor, dec bytes on same gate): 160/244/160/160/160/160/chrome48.
// (throwaway, preserved as evidence; not a judge).
"""
i=s.index("#include <stdint.h>")
s=header+s[i:]
s=s.replace("286?=%llu\\n\"","286?=%llu 274?=%llu 242?=%llu 287?=%llu\\n\"")
s=s.replace("""    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0));""",
"""    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(274,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(287,DOC_PAGE,0,0,0));""")
s=s.replace("""    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0));""",
"""    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(274,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(287,DOC_CHROME,0,0,0));""")
s=s.replace('printf("unknown op285=%llu op286=%llu op278=%llu op240=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(285,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(286,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(278,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(240,9u,0,0,0));',
'printf("unknown op285=%llu op286=%llu op287=%llu op274=%llu op242=%llu\\n",\n    (unsigned long long)hokka_doc_state_op(285,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(286,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(287,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(274,9u,0,0,0),\n    (unsigned long long)hokka_doc_state_op(242,9u,0,0,0));')
s=s.replace('printf("capstone op286 page=%llu chrome=%llu',
'printf("capstone op287 page=%llu chrome=%llu op274 page=%llu chrome=%llu op242 page=%llu chrome=%llu op286 page=%llu chrome=%llu')
s=s.replace("""    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0),""",
"""    (unsigned long long)hokka_doc_state_op(287,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(274,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_PAGE,0,0,0),
    (unsigned long long)hokka_doc_state_op(287,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(274,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(242,DOC_CHROME,0,0,0),
    (unsigned long long)hokka_doc_state_op(286,DOC_CHROME,0,0,0),""",1)
assert s.count("287?=")==2, s.count("287?=")
assert s.count("hokka_doc_state_op(287,DOC_PAGE")==2
pathlib.Path("docs/evidence/issue-206/raw/probe-batch165.c").write_text(s)
print("wrote probe-batch165.c", len(s))
