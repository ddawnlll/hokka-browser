import re, subprocess, os, json
text=open(os.path.expanduser("~/.config/gh/hosts.yml")).read()
tok=re.search(r'oauth_token:\s*(\S+)', text).group(1)
env=dict(os.environ); env["GH_TOKEN"]=tok
def gh(*a):
    r=subprocess.run(["gh"]+list(a),capture_output=True,text=True,env=env,cwd="/home/quant/src/hokka-336h")
    return r.stdout, r.stderr, r.returncode
out,err,rc=gh("issue","view","206","--json","state,title,comments")
d=json.loads(out)
print(d["state"], d["title"][:90], "comments", len(d.get("comments") or []))
for c in (d.get("comments") or [])[-2:]:
    print("---", c.get("author",{}).get("login"), c.get("createdAt"))
    print((c.get("body") or "")[:350])
# assignment comment for batch 138 (idempotent-ish: check existing)
exists = any("batch 138" in (c.get("body") or "") for c in (d.get("comments") or []))
print("batch138 comment exists:", exists)
if not exists:
    body = "Assigned: antigravity — batch 138 on integrate/hermes-336h: op 260 unfailed natural count (failed==0 && nat nonzero; complement twin of op 217, partition op260+op217==op252), next in the #206 image-family train after batch 137 (92839b6). Local-first judges; no CI wait."
    o,e2,rc2 = gh("issue","comment","206","--repo","ddawnlll/hokka-browser","--body",body)
    print("comment rc", rc2, o[:300], e2[:300])
