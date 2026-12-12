#!/usr/bin/env python3
"""Generate pinned realistic and independently authored Experiment 008 fixtures."""
import shutil
from pathlib import Path

ROOT = Path(__file__).resolve().parent
REPO = ROOT.parent.parent.parent
FIX_REPO = REPO / "fixtures"
EXP004_FIX = REPO / "research" / "rendering-004" / "fixtures"

# Reuse pinned realistic pages and local PNG assets from repo
assets_dst = ROOT / "assets"
if not assets_dst.exists() and (EXP004_FIX / "assets").exists():
    shutil.copytree(EXP004_FIX / "assets", assets_dst)

# F01: Wikipedia TR (pinned realistic web snapshot)
if (FIX_REPO / "wikipedia_tr_anasayfa.html").exists():
    shutil.copy2(FIX_REPO / "wikipedia_tr_anasayfa.html", ROOT / "F01_wikipedia_tr.html")

# F02: Documentation page (pinned realistic docs fixture)
if (FIX_REPO / "web_bench_docs.html").exists():
    shutil.copy2(FIX_REPO / "web_bench_docs.html", ROOT / "F02_docs_page.html")

# F03: GitHub-like interface (tabs, file list, diff viewer, periodic status badge tick)
rows_gh = []
for i in range(45):
    bg = "#f6f8fa" if i % 2 == 0 else "#ffffff"
    rows_gh.append(
        f'<div style="display:flex;padding:8px 14px;border-bottom:1px solid #d0d7de;background:{bg};font-size:13px">'
        f'<span style="width:240px;color:#0969da">host/module_{i:02d}.c</span>'
        f'<span style="width:420px;color:#57606a">feat(render): incremental damage slice step {i}</span>'
        f'<span style="color:#57606a">{i+1}h ago</span></div>'
    )
(ROOT / "F03_github_ui.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F03 GitHub-like UI</title>
<style>body{{margin:0;font-family:-apple-system,sans-serif;background:#ffffff;color:#1f2328}}
.hdr{{background:#24292f;color:#fff;padding:12px 24px;font-weight:600}}
.tabs{{background:#f6f8fa;border-bottom:1px solid #d0d7de;padding:10px 24px}}
.badge{{display:inline-block;padding:2px 10px;border-radius:12px;background:#1f883d;color:#fff;font-size:12px}}
.box{{margin:16px 24px;border:1px solid #d0d7de;border-radius:6px;overflow:hidden}}</style></head>
<body>
<div class="hdr">ddawnlll / hokka-browser <span id="ci" class="badge">Checks: 29/29 PASS</span></div>
<div class="tabs">Code &nbsp;&nbsp; Issues (14) &nbsp;&nbsp; Pull requests (3) &nbsp;&nbsp; Research (008)</div>
<div class="box">{''.join(rows_gh)}</div>
<script>
window.__hokka_step = function(tick) {{
  const b = document.getElementById('ci');
  if (b) {{
    b.style.background = (tick % 2 === 0) ? '#1f883d' : '#0969da';
    b.textContent = 'Checks: ' + (28 + (tick % 2)) + '/29 PASS';
  }}
}};
</script></body></html>
""")

# F04: News & image-heavy page (using local pinned assets)
imgs = sorted((assets_dst).glob("*.png")) if assets_dst.exists() else []
cards_news = []
for i in range(24):
    src = f"assets/{imgs[i % len(imgs)].name}" if imgs else ""
    img_tag = f'<img src="{src}" width="240" height="140" style="display:block;background:#ddd">' if src else '<div style="width:240px;height:140px;background:#c8d0d8"></div>'
    cards_news.append(
        f'<div style="display:inline-block;width:260px;margin:10px;padding:10px;border:1px solid #ddd;background:#fff;vertical-align:top">'
        f'{img_tag}<h3 style="margin:8px 0 4px;font-size:15px">Headline Story #{i+1}</h3>'
        f'<p style="margin:0;font-size:13px;color:#444">Verified field report on incremental rasterization and bounded memory ceilings.</p></div>'
    )
(ROOT / "F04_news_images.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F04 News & Image Heavy</title>
<style>body{{margin:0;font-family:Georgia,serif;background:#f4f3ef;color:#111}}
.mast{{background:#111;color:#fff;padding:14px 24px;font-size:20px}}</style></head>
<body><div class="mast">THE DAILY CHRONICLE — EDITION 008</div>
<div style="padding:12px">{''.join(cards_news)}</div></body></html>
""")

# F05: Chat application (low-damage message status / typing indicator visibly inside 800px viewport)
msgs = []
for i in range(10):
    bg = "#eef2ff" if i % 2 == 0 else "#f3f4f6"
    msgs.append(
        f'<div style="margin:6px 16px;padding:8px 12px;border-radius:8px;background:{bg};max-width:640px;font-size:13px">'
        f'<b>User{(i%4)+1}</b>: Message #{i+1} discussing conservative damage propagation bounds.</div>'
    )
(ROOT / "F05_chat_app.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F05 Chat App</title>
<style>body{{margin:0;font-family:-apple-system,sans-serif;background:#ffffff;color:#111}}
.side{{position:fixed;left:0;top:0;width:220px;height:900px;background:#1e293b;color:#e2e8f0;padding:16px}}
.main{{margin-left:240px;padding:16px}}
.composer{{margin:12px 20px;padding:10px;border:1px solid #cbd5e1;border-radius:6px;background:#f8fafc;width:680px}}</style></head>
<body>
<div class="side"><h3>Channels</h3><p># rendering</p><p># formal-proofs</p><p># benchmarks</p></div>
<div class="main">
  <div id="feed">{''.join(msgs)}</div>
  <div id="typing" class="composer">User2 is typing... (frame 0)</div>
</div>
<script>
window.__hokka_step = function(n) {{
  const el = document.getElementById('typing');
  if (el) el.textContent = 'User' + ((n % 4) + 1) + ' is typing' + '.'.repeat((n % 3) + 1) + ' (frame ' + n + ')';
}};
</script></body></html>
""")

# F06: Long scrolling document (~15,000 px height for 60s scroll endurance)
paras = []
for i in range(180):
    paras.append(
        f'<div style="margin:12px 48px;padding:12px 16px;background:#ffffff;border:1px solid #e5e7eb;border-radius:4px">'
        f'<h4 style="margin:0 0 6px;color:#111827">Section {i+1}: Conservative Damage Propagation</h4>'
        f'<p style="margin:0;color:#374151;line-height:1.45">Paragraph {i+1} evaluates whether incremental '
        f'rasterization and integer scroll pixel reuse eliminate redundant CPU and GPU work while preserving '
        f'strict bit-exact equivalence with canonical back-to-front evaluation.</p></div>'
    )
(ROOT / "F06_long_scroll_doc.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F06 Long Scrolling Document</title>
<style>body{{margin:0;font-family:-apple-system,sans-serif;background:#f9fafb}}</style></head>
<body>{''.join(paras)}</body></html>
""")

# F07: Text editor (blinking caret + single active line edit)
lines = []
for i in range(36):
    lines.append(
        f'<div id="ln{i}" style="padding:2px 16px;font-family:monospace;font-size:14px;color:#d4d4d4">'
        f'{i+1:3d} | theorem damage_sound_{i:02d} : SoundDamage R S S_prime Dhat := by exact h</div>'
    )
(ROOT / "F07_text_editor.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F07 Text Editor</title>
<style>body{{margin:0;background:#1e1e1e;color:#d4d4d4;padding:12px 0}}
.active{{background:#264f78}}</style></head>
<body>
<div id="code">{''.join(lines)}</div>
<script>
window.__hokka_step = function(k) {{
  const el = document.getElementById('ln12');
  if (el) {{
    el.style.background = (k % 2 === 0) ? '#264f78' : '#2d3b4d';
    el.textContent = ' 13 | theorem incremental_exact (k = ' + k + ') := rfl' + ((k % 2 === 0) ? '|' : ' ');
  }}
}};
</script></body></html>
""")

# F08: Hover grid (72 cards visibly inside 1020x780, 2 cards swap hover highlight each frame)
cards_hov = []
for i in range(72):
    cards_hov.append(
        f'<div id="c{i}" style="display:inline-block;width:96px;height:40px;margin:4px;padding:5px;'
        f'background:#ffffff;border:1px solid #cbd5e1;border-radius:4px;font-size:12px">Item {i}</div>'
    )
(ROOT / "F08_hover_grid.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F08 Hover Grid</title>
<style>body{{margin:0;padding:12px;background:#f1f5f9;font-family:-apple-system,sans-serif}}</style></head>
<body>{''.join(cards_hov)}
<script>
let prev = 0;
window.__hokka_step = function(step) {{
  const next = step % 72;
  const a = document.getElementById('c' + prev);
  const b = document.getElementById('c' + next);
  if (a) a.style.background = '#ffffff';
  if (b) b.style.background = '#dbeafe';
  prev = next;
}};
</script></body></html>
""")

# F09: Sticky navigation + long scrollable content
sticky_items = []
for i in range(140):
    bg = "#ffffff" if i % 2 == 0 else "#f8fafc"
    sticky_items.append(
        f'<div style="margin:8px 32px;padding:14px;background:{bg};border:1px solid #e2e8f0">'
        f'Row {i+1}: Fixed header overlay must invalidate both old-translated and new screen bounds during scroll.</div>'
    )
(ROOT / "F09_sticky_nav.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F09 Sticky Nav</title>
<style>body{{margin:0;padding-top:64px;font-family:-apple-system,sans-serif;background:#eef2f6}}
.nav{{position:fixed;top:0;left:0;width:1440px;height:56px;background:#0f172a;color:#fff;padding:16px 24px;z-index:10}}</style></head>
<body><div class="nav">Hokka Sticky Header — Fixed Overlay Scroll Test</div>
{''.join(sticky_items)}</body></html>
""")

# F10: Animated opacity (PURE RECT + NESTED OPACITY GROUPS — 100% AR-SCC GPU ELIGIBLE!)
groups = []
for i in range(36):
    gx = 16 + (i % 6) * 162
    gy = 16 + (i // 6) * 124
    gid = ' id="anim_grp"' if i == 0 else ''
    groups.append(
        f'<div{gid} style="position:absolute;left:{gx}px;top:{gy}px;width:150px;height:110px;opacity:0.75">'
        f'  <div style="position:absolute;left:0;top:0;width:150px;height:110px;background:#3366cc;border-radius:8px"></div>'
        f'  <div style="position:absolute;left:10px;top:10px;width:130px;height:90px;opacity:0.65">'
        f'    <div style="position:absolute;left:0;top:0;width:130px;height:90px;background:#cc4433;border-radius:6px"></div>'
        f'    <div style="position:absolute;left:14px;top:14px;width:102px;height:62px;background:#22aa66;opacity:0.8"></div>'
        f'  </div>'
        f'</div>'
    )
(ROOT / "F10_animated_opacity.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F10 AR-SCC Eligible Animated Opacity</title>
<style>body{{margin:0;background:#f7f6f2;overflow:hidden}}</style></head>
<body>{''.join(groups)}
<script>
window.__hokka_step = function(f) {{
  const el = document.getElementById('anim_grp');
  if (el) el.style.opacity = (0.35 + 0.55 * ((f % 20) / 20.0)).toFixed(2);
}};
</script></body></html>
""")

# F11: Complex shadows/borders & overlapping translucent layers (fit 1000x760)
sh_cards = []
for i in range(36):
    x = 16 + (i % 6) * 162
    y = 16 + (i // 6) * 124
    cid = ' id="sh0"' if i == 5 else ''
    sh_cards.append(
        f'<div{cid} style="position:absolute;left:{x}px;top:{y}px;width:145px;height:105px;'
        f'background:rgba(30,64,175,0.22);border:3px solid #1e3a8a;border-radius:10px;padding:8px">'
        f'Card {i}</div>'
    )
(ROOT / "F11_shadows_filters.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F11 Complex Borders & Translucent Layers</title>
<style>body{{margin:0;background:#ffffff;font-family:-apple-system,sans-serif}}</style></head>
<body>{''.join(sh_cards)}
<script>
window.__hokka_step = function(s) {{
  const el = document.getElementById('sh0');
  if (el) el.style.background = (s % 2 === 0) ? 'rgba(220,38,38,0.35)' : 'rgba(30,64,175,0.22)';
}};
</script></body></html>
""")

# F12: Rapid layout mutations (shifting a container height every frame)
mut_rows = [f'<div style="height:26px;margin:4px 24px;background:#e2e8f0;padding:4px 10px">Flow row {i}</div>' for i in range(28)]
(ROOT / "F12_rapid_layout_mut.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F12 Rapid Layout Mutation</title>
<style>body{{margin:0;background:#ffffff;font-family:-apple-system,sans-serif}}</style></head>
<body>
<div id="expander" style="height:40px;margin:12px 24px;background:#3b82f6;color:#fff;padding:8px">Expanding Banner</div>
{''.join(mut_rows)}
<script>
window.__hokka_step = function(t) {{
  const el = document.getElementById('expander');
  if (el) el.style.height = (36 + (t % 5) * 12) + 'px';
}};
</script></body></html>
""")

# F13: Full-screen animation (q = 1.0 worst-case regression test!)
(ROOT / "F13_fullscreen_anim.html").write_text("""<!doctype html>
<html><head><meta charset="utf-8"><title>F13 Fullscreen Animation</title>
<style>body{margin:0;overflow:hidden}</style></head>
<body>
<div id="bg" style="width:1440px;height:900px;background:#223344"></div>
<script>
const cols = ['#223344','#283c52','#314761','#264054','#1d2f40'];
window.__hokka_step = function(i) {
  const el = document.getElementById('bg');
  if (el) el.style.background = cols[i % cols.length];
};
</script></body></html>
""")

# F14: Adversarial fragmented damage (64 scattered small dots inside 1000x760)
dots = []
for i in range(64):
    dx = 16 + (i % 8) * 122
    dy = 16 + (i // 8) * 92
    dots.append(f'<div id="d{i}" style="position:absolute;left:{dx}px;top:{dy}px;width:16px;height:16px;background:#ef4444"></div>')
(ROOT / "F14_adversarial_frag.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F14 Adversarial Fragmented Damage</title>
<style>body{{margin:0;background:#ffffff;overflow:hidden}}</style></head>
<body>{''.join(dots)}
<script>
window.__hokka_step = function(f) {{
  const col = (f % 2 === 0) ? '#ef4444' : '#3b82f6';
  for (let i = 0; i < 64; i++) {{
    const el = document.getElementById('d' + i);
    if (el) el.style.background = col;
  }}
}};
</script></body></html>
""")

# F15: AR-SCC eligible full-damage animation (fit 1000x760)
groups_full = []
for i in range(36):
    gx = 16 + (i % 6) * 162
    gy = 16 + (i // 6) * 124
    groups_full.append(
        f'<div id="fg{i}" style="position:absolute;left:{gx}px;top:{gy}px;width:150px;height:110px;opacity:0.75">'
        f'  <div style="position:absolute;left:0;top:0;width:150px;height:110px;background:#3366cc;border-radius:8px"></div>'
        f'  <div style="position:absolute;left:10px;top:10px;width:130px;height:90px;opacity:0.65">'
        f'    <div style="position:absolute;left:0;top:0;width:130px;height:90px;background:#cc4433;border-radius:6px"></div>'
        f'  </div>'
        f'</div>'
    )
(ROOT / "F15_arscc_full_anim.html").write_text(f"""<!doctype html>
<html><head><meta charset="utf-8"><title>F15 AR-SCC Full Animation</title>
<style>body{{margin:0;background:#f7f6f2;overflow:hidden}}</style></head>
<body>{''.join(groups_full)}
<script>
window.__hokka_step = function(f) {{
  const op = (0.35 + 0.55 * ((f % 20) / 20.0)).toFixed(2);
  for (let i = 0; i < 36; i++) {{
    const el = document.getElementById('fg' + i);
    if (el) el.style.opacity = op;
  }}
}};
</script></body></html>
""")

print("Generated Experiment 008 fixtures in", ROOT)
