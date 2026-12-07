# Blog localization

The research index and The Algebra of Pixels article have complete English, Turkish and German static HTML editions. The article also has localized Markdown editions. Measurement data, equations, code and source titles are shared with the original. Earlier archive articles remain in English.

Language selection on the English entry page prefers an explicit `?lang=en|tr|de` choice, then the existing main-site `hokka-lang` preference, then the first supported browser language, and otherwise English. Direct localized URLs stay stable. The header EN/TR/DE links work without JavaScript; with JavaScript they save the preference and preserve the current section anchor. No translation API or runtime translation service is required.

Serve `hokka-site/` on GitHub Pages or use a local static server. For example: `python3 -m http.server 8080` from the `hokka-site` directory. Keep all files together.

Validation: six HTML editions checked for local links and unique IDs; all three article editions retain 12 figures, 24 source references, identical chart numeric values and bibliography destinations. Nine locale-routing unit tests passed. Turkish/German article layouts rendered at 1440 and 390 px without document overflow. Browser previews use offline font fallback; deployed navigation has not been tested on the live site.
