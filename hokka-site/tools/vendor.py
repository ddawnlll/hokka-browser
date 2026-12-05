#!/usr/bin/env python3
"""Run once before deploying the site, next to index.html:

    python3 tools/vendor.py

Downloads GSAP and the Bricolage Grotesque font into the site itself, so visitors
never contact cdnjs or Google. Without these files the page falls back to the CDNs
(that is what the claude.ai preview does)."""
import os, re, urllib.request
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
UA = "Mozilla/5.0 (Macintosh; Intel Mac OS X 10_15_7) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/124.0 Safari/537.36"
def get(url):
    req = urllib.request.Request(url, headers={"User-Agent": UA})
    with urllib.request.urlopen(req, timeout=30) as r:
        return r.read()
os.makedirs(os.path.join(ROOT, "vendor"), exist_ok=True)
for lib in ("gsap.min.js", "ScrollTrigger.min.js"):
    data = get(f"https://cdnjs.cloudflare.com/ajax/libs/gsap/3.12.5/{lib}")
    open(os.path.join(ROOT, "vendor", lib), "wb").write(data)
    print("vendor/" + lib, len(data), "bytes")
os.makedirs(os.path.join(ROOT, "fonts"), exist_ok=True)
css = get("https://fonts.googleapis.com/css2?family=Bricolage+Grotesque:opsz,wght@12..96,300..800&display=swap").decode()
def local(m):
    url = m.group(1)
    name = re.sub(r"[^A-Za-z0-9._-]", "_", url.rsplit("/", 1)[-1])
    path = os.path.join(ROOT, "fonts", name)
    if not os.path.exists(path):
        open(path, "wb").write(get(url))
        print("fonts/" + name)
    return f"url({name})"
css = re.sub(r"url\((https://fonts\.gstatic\.com/[^)]+)\)", local, css)
open(os.path.join(ROOT, "fonts", "fonts.css"), "w").write(css)
print("fonts/fonts.css written")
