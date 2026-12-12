# Die Algebra der Änderungen

*Der schnellste Pixel ist der, den wir nicht erneut zeichnen.*

12. Dezember 2026 · Hokka Engineering

## Wir optimierten die falsche Einheit

Beim Scrollen durch einen langen Artikel verwandeln sich Buchstaben nicht in andere Buchstaben. Der größte Teil der Seite bewegt sich lediglich nach oben. Trotzdem konnte unser früherer Renderer den gesamten sichtbaren Bereich neu zeichnen und erneut zur GPU übertragen. Wir machten die richtige Arbeit viel zu oft.

In Die Algebra der Pixel fragten wir, ob sich ein Pixel mit weniger Compositing-Operationen berechnen lässt. Besonders in synthetischen Szenen mit verschachtelten Opazitätsgruppen fanden wir nützliche Transformationen. Textlastige Seiten boten dagegen wenig Spielraum. Die Algebra war nicht nutzlos; für große Teile des Webs hatten wir den falschen Engpass gewählt.

Experiment 008 stellt eine andere Frage: Welche Pixel müssen überhaupt berechnet werden? Damage Tracking ist in der Grafik seit Langem bekannt. Wir untersuchen, wie klein, berechenbar und überprüfbar eine solche Implementierung in Hokka sein kann.

## Das alte Bild enthält wertvolle Information

Stellen wir uns eine Schaltfläche vor, die auf die andere Seite der Webseite verschoben wird. Wer nur ihre neue Position zeichnet, lässt die alte stehen. Sowohl alte als auch neue visuelle Grenzen sind relevant. Dazu kommen Clipping, Zeichenreihenfolge, überstehende Glyphen und umgebende Compositing-Gruppen.

Die Menge tatsächlich veränderter Pixel nennen wir D. Um sie exakt zu bestimmen, müssten wir beide Frames rendern – das würde den Zweck verfehlen. Stattdessen berechnen wir eine konservative Region D̂, die D enthält. Außerhalb dieser Region kann das gültige alte Bild weiterverwendet werden. Innerhalb zeichnen wir alle relevanten Beiträge in ihrer ursprünglichen Reihenfolge, nicht nur das veränderte Objekt.

Scrollen ist ein besonders nützlicher Fall. Bei einer ganzzahligen Verschiebung in physischen Pixeln und kompatibler Rasterisierung können wir den überlappenden Bildbereich verschieben und den freigelegten Streifen zeichnen. Bruchteiliges Scrollen, veränderte Abhängigkeiten oder ungültige Oberflächen können einen vollständigen Neuanstrich erfordern. Bei einem neuen Swapchain-Bild setzen wir keinen erhaltenen Inhalt voraus.

D ⊆ D̂

## Was sich auf dem Mac änderte

Auf einem Apple M3 Pro verglichen wir vollständiges und inkrementelles Zeichnen in der nativen Hokka-Anwendung. Beim 60 Sekunden langen Scroll-Test mit einem langen Dokument zeichnete der inkrementelle Pfad nur 3,1 % der ursprünglichen Pixelzahl. Die Prozessenergie sank von 97,85 J auf 19,96 J, also um 79,6 % in diesem Test.

In der Chat-Fixture reduzierte die CoreGraphics-Ablation die Rendering-Wandzeit von 2,127 ms auf 0,526 ms und die Prozessenergie von 2.802 mJ auf 556 mJ. Bei der WebGPU-Opazitätsanimation sank die GPU-Zeit mit Damage und AR-SCC von 58,41 ms auf 7,76 ms. Damage allein erreichte 7,86 ms. Der größte Gewinn entstand hier durch weniger Zeichnen, nicht durch einfachere Pixelausdrücke.

Das sind Vergleiche innerhalb von Hokka mit festgelegten Fixtures aus dem ursprünglichen v1-Experiment. Die primäre Ablation umfasste sieben Läufe pro Konfiguration. Die Zahlen sind weder die gesamte CPU-Auslastung des Browsers noch Aussagen zur Akkulaufzeit oder Überlegenheit gegenüber Chrome und Firefox.

## Änderungen zu finden darf nicht selbst zum Engpass werden

Unsere erste Implementierung verschwendete selbst Arbeit. Sie haschte auch Text außerhalb des sichtbaren Ausschnitts und verglich Szenenelemente anhand ihrer Listenposition. Eine Einfügung konnte alle folgenden Elemente verändert erscheinen lassen. Lange Dokumente überschritten die Snapshot-Kapazität und erzwangen vollständiges Zeichnen.

V2 speichert sichtbare Zeichentokens, verarbeitet Text in Acht-Byte-Schritten und ordnet Tokens mit begrenzter Suche unter Erhalt der Zeichenreihenfolge einander zu. Auswahl und DevTools-Markierungen sind Overlay-Tokens. Eine feste Liste aus sechzehn Rechtecken führt Bereiche zusammen, wenn die zusätzliche Zeichenarbeit vertretbar ist. Der Tracker belegt 64.040 Byte; etwa 22 KiB Stack kommen während der Analyse hinzu, ohne Heap-Allokationen im Analyzer.

Im Linux-Referenzpainter sank die Analysezeit langer Dokumente von 76,0 auf 8,8 Mikrosekunden. Bei Textauswahl fiel die gezeichnete Fläche von 100 % auf 1,4 %. Eine weitere experimentelle Idee kopiert um ganze Pixel verschobenen Inhalt; sie bleibt in nativen Renderern deaktiviert. Diese Ergebnisse sind von den v1-Energiemessungen auf dem Mac zu unterscheiden.

| Arbeitslast | Analysezeit (µs) | Gezeichnete Fläche, v1 → v2 |
|---|---:|---:|
| Wikipedia TR | 54.3 → 17.6 | 9.0% → 9.0% |
| Long document / Uzun doküman / Langes Dokument | 76.0 → 8.8 | 9.0% → 9.0% |
| Selection / Seçim / Auswahl | 35.5 → 9.6 | 100% → 1.4% |
| 2,401 items / öğe / Elemente | — → 26.7 | 100% → 9.0% |
| 64 cells / hücre / Zellen | 3.1 → 5.7 | 100% → 20.7% |

Linux-x86-64-VM; 1020 × 800, Skalierung 1; 24 Frames pro Arbeitslast, Median aus fünf Analyseläufen je Frame. Ursprüngliche v2-Ergebnisse vor den Review-Korrekturen, keine nativen GPU-Zeiten.

## Korrektheit vor Geschwindigkeit

Ein schneller Renderer hilft nicht, wenn alte Pixel auf dem Bildschirm bleiben. Lean prüfte 29 Deklarationen des abstrakten v1-Modells, darunter das Theorem zur inkrementellen Aktualisierung und Gegenbeispiele zu unsicheren Regeln. Die ursprünglichen v1-Tests meldeten keine Byte-Abweichung in 14.126 Übergängen, der v2-Linux-Harness keine in 27.000 zufälligen Frames.

Diese Ergebnisse haben Grenzen. Die Beweise betreffen die modellierte Semantik, nicht den gesamten C-Code, CSS oder GPU-Hardware. Gerundetes 8-Bit-Alpha-Compositing ist nicht allgemein assoziativ. Token-Hashes können kollidieren; die v2-Zuordnungsregeln sind noch nicht durch den Lean-Kernel verifiziert.

Das unabhängige Review fand echte Fehler: Unterlängen von Glyphen konnten fehlen, und Gleitkomma-Koordinaten konnten beim Scrollen eine Pixelzeile verfälschen. Die Korrekturen erweitern die Grenzen und verweigern Wiederverwendung, wenn die modellierten Pixelkanten nicht exakt verschoben werden. Im Mac-Harness gab es danach bei 58 Live-Szenenschritten keine Abweichungen. Die Prüfung erhöhte in einigen Scroll-Fixtures den gezeichneten Anteil von 9,0 % auf 12,9 %. Diesen Preis akzeptieren wir; Bitgleichheit aller antialiasierten CoreGraphics-Ausgaben behaupten wir nicht.

## Der Preis der geringeren Arbeit

Pixel zu behalten ist nicht kostenlos. Im ursprünglichen Metal-UMA-Experiment erhöhte die zusätzliche Viewport-Oberfläche den maximalen physischen Speicherbedarf um 12,1–15,3 MiB. Auch Damage-Analyse kostet Zeit. Ändert sich ein großer Teil des Bildschirms, ist vollständiges Zeichnen günstiger; wir verwenden anhand der v1-Messungen eine konservative Schwelle von 40 %. Globale Layout-Neuberechnung und Vollbildanimationen zeigten im ursprünglichen Experiment Regressionen.

Die Implementierung wurde zusammengeführt, doch Damage Rendering bleibt experimentell und optional (HOKKA_DAMAGE=1). Native Windows- und Linux-Shell-Validierung sowie vergleichbare native v2-Energiewerte fehlen in den zitierten Experimenten. Die gesamte v1-Messmatrix wurde auf dem zusammengeführten Stand nicht erneut ausgeführt.

Als Nächstes wollen wir auch unnötige Analyse vermeiden. Ein zuverlässiges Scene-Revision-Signal könnte helfen, wenn die Szene unverändert ist. Das ist eine Forschungsrichtung, kein gemessener Gewinn.

## Weniger Arbeit

Die Algebra der Pixel und die Algebra der Änderungen ergänzen sich. Die eine fragt, wie sich ein notwendiger Pixel wirtschaftlicher berechnen lässt. Die andere fragt, ob er überhaupt erneut berechnet werden muss. Keine von beiden erfordert einen zweiten Szenengraphen oder eine neue Browserarchitektur.

Fortschritt bedeutet für Hokka nicht einfach eine höhere Bildrate. Es bedeutet, dasselbe sichtbare Ergebnis mit weniger Berechnung zu erreichen und die Kosten für Speicher, Korrektheit und Energie offenzulegen. Wir möchten lieber weniger zeichnen als schneller mehr zeichnen.

## Quellen und Reproduktion

- [Experiment 008 — PR #215](https://github.com/ddawnlll/hokka-browser/pull/215)
- [Damage v2 — PR #216](https://github.com/ddawnlll/hokka-browser/pull/216)
- [Experiment 008 v1 — results](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/RESULTS.md)
- [Damage v2 — results & post-review fixes](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/docs/research/rendering-008/DAMAGE_V2.md)
- [Lean audit (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/PROOF_AUDIT.md)
- [Reproduction (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/REPRODUCE.md)
- [Implementation](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/host/damage.c)
