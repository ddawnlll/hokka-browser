# Hokka website

Static site, no build step. Open `index.html` or put the folder on any static host
(GitHub Pages, Netlify, Cloudflare Pages, your own server).

## Before going live

1. Self-host the font and animation library (so visitors never contact Google or cdnjs):

       python3 tools/vendor.py

   This creates `vendor/` (GSAP) and `fonts/` (Bricolage Grotesque). Without them the
   page falls back to the CDNs automatically.

2. Links: in `index.html`, search for `const LINKS` and fill in `discord` and `sponsor`.
   Empty values hide their buttons. Update `repo` and `download` if the repo is renamed.

3. Share preview: replace `og.png` in the `og:image` and `twitter:image` meta tags with
   the full address, e.g. `https://your-domain/og.png`.

## Files

- `index.html`: the whole site (TR / EN / DE, light / dark)
- `og.png`: 1200×630 link preview card
- `favicon.svg`: the favicon file (the page also has it inline)
- `brand/`: Hokka mark in four colourways
- `tools/vendor.py`: downloads GSAP and the font into the site
