# Hokka research editorial revision

- Main article: `blog/the-algebra-of-pixels.html`
- Plain-text edition: `blog/the-algebra-of-pixels.md`
- Figure data: `blog/data/algebra-of-pixels-figures.json` and `.csv` (32 plotted data points with units, source and status).
- `blog/editorial.css` follows the homepage's Bricolage Grotesque family and grey/ink-blue tokens; native system fallback when the existing Google Fonts import is unavailable. No font files included.
- 12 numbered figures and one conceptual cover; charts use native HTML/CSS and diagrams use inline SVG with descriptions. All content and data render without JavaScript.
- Draft `noindex` is intentionally retained. Existing archive pages and homepage are unchanged. No live deployment performed.
- Benchmark values derive from prior research reports and the existing article's pinned references, not a new experiment. Illustrative coefficient arithmetic is not a measured gain.
- Visual reference: https://www.anthropic.com/research/migrating-api-to-rust (editorial hierarchy, descriptive captions, evidence beside prose; not copied artwork or text).

Serve from the site root: `python3 -m http.server 8080`, then open `/blog/the-algebra-of-pixels.html`.
