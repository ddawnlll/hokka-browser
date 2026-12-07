# Die Algebra der Pixel

Den Aufwand des Webrenderings reduzieren und beweisen, welche Berechnungen entfallen dürfen.

Hokka Engineering · 7. Dezember 2026 · Forschungsentwurf

Bei der Untersuchung des Speicherbedarfs von Hokka stellten wir fest, dass ein kurzer Scrolltest den physischen Speicherbedarf des Browsers fast verdreifachen konnte. Wir wollten wissen, welcher Anteil dieser Kosten auf Zwischenbilder entfällt und wie viel Rechenarbeit sich vor der GPU-Ausführung vereinfachen lässt.

In drei Experimenten implementierten wir einen fusionierten Compositor, ergänzten algebraische Reduktionen und prüften ausgewählte Transformationen mit Lean 4. In einer bewusst reduzierbaren Testszene mit Tiefe 16 sank die GPU-Ausführungszeit von 11.32 auf 4.91 ms. Der Ansatz war jedoch gelegentlich langsamer als andere Ausführungswege; unser erster parametrischer Prototyp benötigte zusätzlich 125 MiB für Koeffiziententexturen.

Dieser Artikel beschreibt die Techniken, die Belege dafür und die Lücken zwischen dem formalen Modell und einem produktionsreifen Browser.

## Warum Compositing reduzieren?

In unserer ersten Untersuchung lag der physische Speicherbedarf eines nahezu leeren Hokka-Fensters bei rund 101 MiB. Ein kurzer aktiver Scrolltest näherte sich 290 MiB. Das Dokument war klein, die umgebenden Rendering- und Präsentationsressourcen waren es nicht. [[1]](https://github.com/ddawnlll/hokka-browser/pull/114)

Bei 2560 × 1600 hat eine RGBA32Float-Oberfläche eine logische Größe von 62.5 MiB. Ausrichtung, Treiberressourcen und Präsentationspuffer sind darin noch nicht enthalten. Einige CSS-Effekte benötigen Zwischenergebnisse, aber nicht jedes Zwischenergebnis muss als vollständige Textur vorliegen.

Experiment 002 untersuchte einen Spatial Compositing Compiler (SCC). Bei geeigneten Source-over-Operationen und isolierten Opazitätsgruppen hält er Zwischenwerte in einem pixellokalen GPU-Programm, statt eine Reihe von Oberflächen zu beschreiben.

#### Zwei Wege zur Auswertung eines Compositing-Ausdrucks

Abbildung: Multipass materialisiert drei Zwischenflächen; fusionierte Auswertung hält geeignete Werte lokal und schreibt die endgültige Ausgabe.

**Abb. 1.** Darstellung des Ausführungsmodells. Reale Renderer können Oberflächen wiederverwenden, Durchläufe zusammenführen oder zwischengespeicherte Ausgaben behalten; Fusion ist nicht für jede Szene erforderlich.

#### Speicherbedarf des experimentellen Renderers

| Workload | Methode | Wert (MiB) |
| --- | --- | --- |
| Tiefe 8 | Multipass-Referenz | 595.3 |
| Tiefe 8 | Fusionierter SCC | 281.1 |
| Tiefe 16 | Multipass-Referenz | 808.5 |
| Tiefe 16 | Fusionierter SCC | 281.0 |

**Abb. 2.** Differenzen des physischen Speicherbedarfs, nicht der gesamte Browserspeicher. 2560 × 1600, RGBA32Float, Apple M3 Pro, Akku / Stromsparmodus aktiv. Tiefe 16: 527.5 MiB geringere Differenz gegenüber der konkreten Multipass-Referenz; die logische Scratch-Allokation sank von 551.39 MiB auf null. Kein allgemeiner Speichervorteil gegenüber optimierten Renderern mit Ressourcenwiederverwendung oder Tile-local-Ausführung. Quelle: [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122).

Derselbe Ansatz kann auf kleineren Oberflächen verlieren. Bei der Wiederholung am Netzstrom benötigte der optimierte Multipass für eine RGBA8-Szene mit 1280 × 800 0.4151 ms, die fusionierte Compute-Ausführung 0.9867 ms. Hardwarezähler zur Klärung der Ursache haben wir noch nicht erhoben. Fusion ist eine Option, keine Pflicht. [[5]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)

#### Ein kleineres Ausgabeformat kehrt das Ergebnis um

| Workload | Methode | Wert (ms) |
| --- | --- | --- |
| 1280 × 800 · RGBA8 · Tiefe 8 | Optimierter Multipass | 0.4151 |
| 1280 × 800 · RGBA8 · Tiefe 8 | Fusionierter Compute | 0.9867 |

**Abb. 3.** Mediane GPU-Zeit der Wiederholung von Experiment 002 am Netzstrom. Optimierter Multipass ist 2.38× schneller. Die Cache-Erklärung ist eine Hypothese; GPU-Zähler wurden nicht erhoben. [Quelle und Reproduktion](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md).

## Compositing als Algebra

Als Nächstes betrachteten wir Compositing nicht mehr nur als Folge von Zeichenbefehlen. Eine premultiplizierte Source-over-Ebene lässt sich als affiner Transfer *L* = (*c*, τ) darstellen, wobei *c* die premultiplizierte Farbe und τ = 1 − α die Transmittanz ist. Ihre Wirkung auf den Hintergrund *x* lautet:

TL(x) = c + τx

Liegt A vor B, lautet der zusammengesetzte Transfer:

A ∘ B = (cA + τAcB, τAτB)

Die Operation ist assoziativ mit dem neutralen Element (0, 1), aber nicht kommutativ. Die Zeichenreihenfolge bleibt erhalten. Bei τA = 0 absorbiert der opake Vordergrund alle Beiträge dahinter. Die Mathematik folgt der etablierten Porter–Duff-Komposition, keinem neuen Mischgesetz. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/)

Bei einer isolierten Gruppe wird die Opazität *a* nach der Komposition ihrer Kinder angewandt:

Ga(c, τ) = (ac, 1 − a(1 − τ))

Ga(Gb(X)) = Gab(X)

Damit lassen sich bestimmte verschachtelte Operationen zusammenfassen. Die Opazität darf jedoch nicht beliebig über überlappende Kinder verteilt werden. Der Compiler muss vor jeder Transformation deren Voraussetzungen prüfen.

#### Warum Gruppenopazität nicht immer auflösbar ist

Abbildung: Zwei überlappende schwarze Rechtecke bei 50 Prozent Gruppenopazität bleiben im Schnittbereich gleich dunkel; 50 Prozent pro Rechteck ergeben dort 75 Prozent Schwarz.

**Abb. 4.** Bei falsch verteilter Opazität wird der Schnittbereich überlappender Kinder dunkler. Dies ist ein Gegenbeispiel, kein Benchmark. Quelle: [Lean-Theoreminventar](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

## Verifikation der Transformationen

Experiment 003 führt Lean 4 und Mathlib ein, um eine begrenzte Compositing-Sprache, einen Referenzoptimierer, Bytecode-Auswertung und geordnete Reduktionsbäume zu spezifizieren. Das aufgezeichnete Lean-4.19.0-Audit führt 23 Deklarationen ohne `sorryAx` oder eigene domänenspezifische Axiome auf. [[6]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt) [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md) [[23]](https://lean-lang.org/doc/reference/latest/)

#### Was der Beweis des Referenzcompilers zeigt

Abbildung: Originaler und reduzierter Ausdruck werden in derselben Umgebung ausgewertet. Lean prüft die Gleichheit der Modellausgaben.

**Abb. 5.** Das Theorem `reduce_sound` beweist Gleichheit im exakten Modell. Implementierung mit endlicher Präzision, Layout und Abdeckung liegen außerhalb dieses Beweises.

`composeRGBA_assoc`
:   Assoziativität in exakter Arithmetik.

`reduce_sound`
:   Semantikerhaltung des Referenzoptimierers.

`exec_compileExpr`
:   Ausführungsäquivalenz des Referenzbytecodes.

`parametric_exact`
:   Affine Faktorisierung einer einzelnen Opazität.

`treeEval_eq_evalStack`
:   Geordnete Baum- und sequenzielle Auswertung stimmen überein.

`certified_early_exit`
:   Intervallsatz für monotone Quantisierung.

```
theorem compose_assoc (a b c : Transfer) :
    compose (compose a b) c =
    compose a (compose b c) := by
  ext <;> simp [compose] <;> ring
```

Dies sind Beweise für das spezifizierte mathematische Modell. Sie beweisen weder den C/Goose-Compiler noch den Metal-Shader, die Gleitkommarundung oder den gesamten CSS-Standard. Räumliches Pruning und abhängiges Überspringen beruhen auf externen Voraussetzungen; geometrische Abdeckung und deren produktive Prüfimplementierung sind nicht durchgängig bewiesen.

Wir fanden auch eine fehlerhafte Optimierung. Liegt die Resttransmittanz bei einem Front-to-back-Durchlauf unter 1/512, scheint der verbleibende Beitrag zu klein, um eine 8-Bit-Ausgabe zu verändern. Doch 0.4995 plus 0.001 überschreitet die Rundungsgrenze zwischen 127 und 128. Die Abkürzung ist ungültig.

#### Das Gegenbeispiel: Ein kleiner Beitrag kann ein Pixel ändern

Abbildung: Der normalisierte Wert 0.4995 ergibt 127; die Addition von 0.001 überschreitet die Grenze bei 0.5000 und ergibt 128.

**Abb. 6.** Das formale Gegenbeispiel nutzt ein lokales Modell der UNORM8-Grenze. Die Darstellung rundet normalisierte positive Werte auf den nächsten Wert. Quelle: [Referenzbeweise zur Quantisierung](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean).

Eine gültige Alternative besteht darin, den endgültigen Kanal für einen normalisierten Rest in [0, 1] zwischen *c* und *c* + τ einzuschließen. Bildet ein monotoner Quantisierer Q beide Endpunkte auf denselben Code ab, haben alle Zwischenwerte denselben Code:

Q(c) = Q(c + τ) ⇒ Q(c + τu) = Q(c),   0 ≤ u ≤ 1

Die reale GPU-Nutzung erfordert konservative Grenzen für endliche Präzision, eine kompatible Farbausgabepipeline und gültige Abdeckungsannahmen. Der Beweis ist ein Sicherheitskriterium, keine Behauptung, dass jeder Shader es korrekt implementiert. [[8]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean) [[16]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)

## Was sich in den GPU-Experimenten änderte

AR-SCC übersetzt Hokkas Szene in einen temporären reduzierten Plan. Der Forschungsrunner vergleicht denselben fusionierten Ausführungspfad mit deaktivierten und aktivierten algebraischen Reduktionen. Der Benchmark enthält außerdem einen als Tile-local bezeichneten fragmentbasierten Pfad, der den reduzierten Plan nutzt. [[9]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c) [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[11]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)

Apple M3 Pro, 18 GiB; macOS 26.1; Netzstrom, Stromsparmodus aus; 7 unabhängige Starts × 30 Frames; RGBA32Float. GPU-Zeiten sind keine Browser-Framezeiten.

#### Reduzierbare Gruppen sind günstiger auszuwerten

| Workload | Methode | Wert (ms) |
| --- | --- | --- |
| Tiefe 8 · reduzierbar | Ursprünglicher SCC | 5.6211 |
| Tiefe 8 · reduzierbar | AR-SCC | 2.8785 |
| Tiefe 8 · reduzierbar | Tile-local | 2.8673 |
| Tiefe 16 · reduzierbar | Ursprünglicher SCC | 11.3226 |
| Tiefe 16 · reduzierbar | AR-SCC | 4.9148 |
| Tiefe 16 · reduzierbar | Tile-local | 5.0528 |
| Tiefe 32 · weniger reduzierbar | Ursprünglicher SCC | 7.0797 |
| Tiefe 32 · weniger reduzierbar | AR-SCC | 7.1804 |
| Tiefe 32 · weniger reduzierbar | Tile-local | 6.9566 |

**Abb. 7.** Mediane GPU-Ausführungszeit (niedriger ist besser), nicht die vollständige Framezeit. Tiefe 8 und 16 enthalten bewusst redundante verschachtelte Gruppen; Tiefe 32 ist eine andere, weniger reduzierbare Testszene. Ursprünglicher SCC und AR-SCC verwenden denselben fusionierten Kernel mit unterschiedlichen Reduktionsflags. Tile-local ist der Fragmentpfad des Runners, kein Vergleich mit allen kachelbasierten Renderern. Quelle: [Experiment 003 — GPU-Rohzeitübersicht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal-Benchmarkrunner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Generator der Benchmark-Testszene](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py). [Diagrammdaten herunterladen (CSV)](data/experiment-003-summary.csv).

Bei Tiefe 16 sinkt die Zahl der Operationen von 96 auf 64, die GPU-Zeit von 11.3226 auf 4.9148 ms: eine mediane Beschleunigung um Faktor 2.30 gegenüber unreduziertem SCC. Tiefe 32 verliert trotz weniger Operationen etwa 1.4 %. Räumlicher Aufwand und Shader-Kosten bleiben relevant.

Auch die Streuung ist wichtig. Bei Tiefe 16 liegt der Median der p95-Werte pro Start bei 8.4687 ms für AR-SCC und 6.2493 ms für Tile-local. Der kleine Medianvorteil gegenüber Tile-local belegt keine allgemeine Überlegenheit. [[4]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)

#### Verdeckte Arbeit eliminieren

| Workload | Methode | Wert (ms) |
| --- | --- | --- |
| 100 verdeckte Rechtecke | Ursprünglicher SCC | 5.0000 |
| 100 verdeckte Rechtecke | AR-SCC | 0.1341 |
| 100 überlappende Rechtecke | Ursprünglicher SCC | 4.1416 |
| 100 überlappende Rechtecke | AR-SCC | 2.7366 |
| 100 überlappende Rechtecke | Tile-local | 2.5265 |

**Abb. 8.** Die Occlusion-Testszene enthält bewusst 100 gleich große verdeckte Rechtecke. Konstantenfaltung und Occlusion reduzieren gemeinsam 101 Operationen auf eine; Faktor 37.3 bezieht sich auf den unreduzierten SCC, nicht auf die Occlusion-Implementierung eines ausgereiften Browsers. Quelle: [Experiment 003 — GPU-Rohzeitübersicht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Generator der Benchmark-Testszene](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Entscheidend ist, dass die AR-SCC-Tests bei Tiefe 8 und 16 dieselbe physische Speicherdifferenz wie der ursprüngliche SCC melden: 305.1 MiB. Auch die Occlusion-Szene bleibt bei 164.2 MiB. Der algebraische Pass belegt in diesen Konfigurationen weniger Rechenarbeit, keine zusätzliche gemessene Speicherersparnis.

Der Runner vergleicht 129 Stichprobenpixel bei anfänglicher Opazität mit einer CPU-Auswertung des erzeugten Plans. Das zeigt begrenzte Backend-Übereinstimmung; allein kann es weder jeden fehlerhaften Compiler-Rewrite erkennen noch vollständige Bildgleichheit über Animationen beweisen. Das Projekt meldet außerdem 10 bestandene lokale WPT-artige Tests und 20 differenzielle Tests mit festen Seeds, keinen vollständigen Upstream-WPT-Erfolg. [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[17]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)

## Wenn sich nur ein Parameter ändert

Sei der Inhalt einer isolierten Gruppe konstant, und nur ihre Opazität *a* verändere sich. A bezeichne die darüberliegenden Ebenen, G die Gruppe und B den aufgelösten Hintergrund darunter. Dann gilt:

F(a) = cA + τA[acG + (1 − aαG)B]

F(a) = K + aV

Dabei gilt K = cA + τAB und V = τA(cG − αGB). Sobald K und V vorliegen, durchläuft der Ausdruck pro Pixel nicht mehr die ursprüngliche Gruppentiefe. Die mathematische Äquivalenz ist mit Lean geprüft. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### Parametrische Auswertung tauscht Speicher gegen GPU-Zeit

| Workload | Methode | Wert (ms) |
| --- | --- | --- |
| GPU-Zeit · Tiefe 32 | AR-SCC | 7.0453 |
| GPU-Zeit · Tiefe 32 | Parametrisch | 2.1654 |

| Workload | Methode | Wert (MiB) |
| --- | --- | --- |
| Physische Speicherdifferenz | AR-SCC | 305.1 |
| Physische Speicherdifferenz | Parametrisch | 434.2 |

**Abb. 9.** Das gemeldete Zeitverhältnis von 3.25× pro Frame und der GPU-seitige Break-even nach vier Frames sind explorativ: Nur der parametrische Pfad änderte während der Messung die Opazität, und eine optimierte Retained-Compositing-Animationsreferenz fehlt. Die zusätzlich gemessene physische Speicherdifferenz beträgt 129.1 MiB. Quelle: [Experiment 003 — GPU-Rohzeitübersicht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal-Benchmarkrunner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Generator der Benchmark-Testszene](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Dichte K- und V-Texturen führen die Ressourcenkosten wieder ein, die den SCC motiviert hatten. Eine kompakte räumliche Koeffizientendarstellung ist unsere nächste Hypothese, kein Ergebnis. Regionen mit identischen Koeffizienten sollen einmal repräsentiert werden, statt dieselben Werte an jedem Pixel zu speichern.

#### Die zu untersuchende Darstellung

Abbildung: Dichte Koeffizientenpaare speichern wiederholte Werte pro Pixel. Eine räumliche Darstellung könnte drei Paare in drei Regionen teilen.

**Beispielhafte Nutzdaten:** Bei 2560 × 1600 kosten zwei RGBA32Float-Koeffizienten pro Pixel 125 MiB. Könnten 1,000 verschiedene Regionsprogramme jeweils ein 32-Byte-Paar nutzen, beanspruchten diese Paare 31.25 KiB vor Geometrie-, Lookup- und Cache-Kosten.

**Abb. 10.** Nur beispielhafte Nutzdatenrechnung. Sie setzt ein Paar pro Region voraus und schließt Geometrie, Suchindizes, Regionsmetadaten, Übergänge, Caches, Ausgabepuffer und Treiberspeicher aus. Noch keine Sparse-Implementierung oder gemessene Einsparung.

## Aktualisierung einer geordneten Komposition

Die assoziative Operation erlaubt einen geordneten Reduktionsbaum. Werden Zwischentransfers gespeichert, müssen bei einer Blattänderung nur dessen Vorfahren neu berechnet werden. Die Äquivalenz des Referenzbaums zur sequenziellen Komposition ist in Lean geprüft. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### Geordneter Reduktionsbaum

Abbildung: Acht Blätter in einem geordneten balancierten Reduktionsbaum; eine Änderung am sechsten Blatt aktualisiert nur dessen drei Vorfahren.

**512 Blätter:** 511 sequenzielle Kombinationen gegenüber 9 Neukombinationen der Vorfahren nach einer Blattänderung. Das ist eine Operationszahl, keine vollständige Framezeit.

**Abb. 11.** Ein balancierter Baum aus 512 punktweisen Operatoren benötigte im C-Prototyp bei jeder von 50 zufälligen Blattänderungen neun Neukombinationen; die beobachtete FP32-Abweichung lag unter 10⁻⁵. Zur Lesbarkeit zeigt das Diagramm acht Blätter. Räumliche Indizierung, Pixelauswertung und Speicherung sind nicht mitgezählt. Quelle: [Experiment 003 — GPU-Rohzeitübersicht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Lean-Theoreminventar](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

Das ist eine Chance für sparse Updates, keine gemessene Rendering-Beschleunigung um Faktor 56.8. Die Erweiterung der Datenstruktur auf beliebige 2D-Regionen bei begrenztem Speicher bleibt offen.

## Was wir über den Speicherbedarf wissen

Wir erfassten Momentaufnahmen des physischen Speicherbedarfs von Hokka, Safari, Chrome und Firefox in zwei lokalen HTML-Testszenen. Die Ergebnisse helfen, den aktuellen Produkt-Footprint zu verstehen, belegen aber keine gleichwertige Rendering-Arbeit.

#### Explorative Speichermessungen von vier Browsern

| Workload | Methode | Wert (MiB) |
| --- | --- | --- |
| Test mit verschachtelter Opazität | Hokka | 102.64 |
| Test mit verschachtelter Opazität | Safari | 244.88 |
| Test mit verschachtelter Opazität | Chrome | 459.79 |
| Test mit verschachtelter Opazität | Firefox | 918.65 |
| Scrollbare Testszene · kein aktives Scrollen | Hokka | 103.81 |
| Scrollbare Testszene · kein aktives Scrollen | Safari | 409.32 |
| Scrollbare Testszene · kein aktives Scrollen | Chrome | 481.54 |
| Scrollbare Testszene · kein aktives Scrollen | Firefox | 836.70 |

**Abb. 12.** Mediane des physischen Speicherbedarfs, sieben Starts in wechselnder Reihenfolge, Netzstrom. Hokka läuft in einem Prozess; Safari, Chrome und Firefox nutzen mehrere Prozesse und Sicherheitsgrenzen. Das Harness prüft weder gleiche Viewports noch visuelle Ausgabe und injiziert keine aktive Scrollbewegung. Dies sind Momentaufnahmen, kein Scroll-Performance-Test. Quelle: [Messharness für Browser](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py), [Browserspeicherbericht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md).

Hokkas experimentelle Metal-Kernel sind noch nicht mit der Live-Fenster-Swapchain verbunden. Die Anwendung führt den reduzierten CPU-Plan über CoreGraphics mit Fallback aus. Die Browsermessungen können daher nicht dem GPU-AR-SCC zugeschrieben werden. Das Harness erfasst fehlgeschlagene Speicherabfragen zudem als null, ein weiterer Grund für die explorative Einordnung. [[12]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py) [[15]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)

Moderne Engines optimieren seit Langem Retained Compositing, Occlusion und Ressourcenwiederverwendung. Chromium RenderingNG, Firefox WebRender und Vellos GPU-Arbeit sind relevanter Stand der Technik. Wir erheben keinen Weltneuheitsanspruch. Unser Forschungsbeitrag ist die Integration expliziter Compositing-Semantik, ausgewählter Lean-Beweise und gemessener Ausführungsstrategien in Hokka. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/) [[20]](https://developer.chrome.com/docs/chromium/renderingng-architecture) [[21]](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/) [[22]](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)

## Was noch zu messen ist

Unser stärkstes bisheriges Ergebnis ist, dass ausgewählte redundante Berechnungen ohne Änderung der exakten Referenzsemantik reduziert werden können und das resultierende GPU-Programm messbar günstiger sein kann. Die nächste Frage ist, ob diese Gewinne in einer vollständigen Rendering-Pipeline bestehen bleiben.

### GPU-Arbeit reduzieren

In bewusst reduzierbaren Testszene mit Tiefe 8 und 16 maßen wir eine mediane GPU-Beschleunigung von Faktor 1.95–2.30. Mit unabhängigen, zuvor nicht verwendeten Workloads und optimierten Retained-Referenzen müssen wir untersuchen, wie häufig solche Reduktionen auf realistischen Seiten vorkommen.

### Koeffizientenspeicher reduzieren

Räumliche Wiederverwendung könnte dichte K/V-Speicherung ersetzen, wo die Geometrie es erlaubt. Diese Einsparung haben wir nicht gemessen. Eine brauchbare Implementierung muss Index-, Invalidierungs-, Cache- und Fallback-Kosten berücksichtigen.

### Frame-Pacing und Energie

Punktweise Baumupdates erfordern logarithmisch viele Neukombinationen; räumliche End-to-End-Updates wurden jedoch nicht gemessen. Weniger Zwischenallokationen könnten auch Datenverkehr oder Energiebedarf senken; hierfür sind Hardwarezähler und Energiemessungen erforderlich.

Auch der adaptive Planner bleibt offen: Die gemeldeten 3/4 Entscheidungen sind im Auswertungsskript fest codiert, keine Vorhersagen eines Planners für unbekannte Workloads. Wir sollten reale Entscheidungen und ihren Abstand zur besten Strategie unter expliziten Speicher- und Korrektheitsgrenzen messen. [[14]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)

Vor Aussagen über Browsergewinne brauchen wir Live-GPU-Integration, Upstream-WPT-Abdeckung, vollständige Bild- und Animationsvergleiche, identische Viewports, verifizierte aktive Eingabeverläufe und zuverlässige Prozesszuordnung. Numerische Korrektheit muss exakte Algebra mit der Implementierung endlicher Präzision verbinden.

Drei Experimente führten uns von der Speicherzuordnung über GPU-lokale Ausführung zu einer Compositing-Sprache mit formal geprüften Reduktionen. Die verbleibende Herausforderung ist, diese Mathematik kompakt genug für einen realen Browser zu halten.

## Quellen und Reproduzierbarkeit

Alle folgenden Hokka-Mess- und Beweislinks verweisen auf die ursprüngliche Forschung oder den festgelegten Commit `20ea01d` von Experiment 003. Die Diagramme verwenden berichtete Ergebnisse; sie wurden für diesen Artikel nicht unabhängig erneut erhoben.

1. [Experiment 001 — Rendering Investigation](https://github.com/ddawnlll/hokka-browser/pull/114)
2. [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122)
3. [Experiment 003 — The Algebra of Pixels](https://github.com/ddawnlll/hokka-browser/pull/123)
4. [Experiment 003 — GPU-Rohzeitübersicht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)
5. [Wiederholung von Experiment 002 am Netzstrom](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)
6. [Lean-Beweis- und Axiomenaudit (roh)](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt)
7. [Lean-Theoreminventar](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)
8. [Referenzbeweise zur Quantisierung](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean)
9. [CPU-Compilerimplementierung](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c)
10. [Metal-Benchmarkrunner](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m)
11. [Generator der Benchmark-Testszene](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)
12. [Messharness für Browser](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py)
13. [Browserspeicherbericht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md)
14. [Planner-Auswertungsskript](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)
15. [Unabhängige Begutachtung](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)
16. [Numerische Fehleranalyse](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)
17. [Korrektheitsbericht](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)
18. [Porter & Duff, Compositing Digital Images (1984)](https://doi.org/10.1145/800031.808606)
19. [W3C Compositing and Blending Level 1](https://www.w3.org/TR/compositing-1/)
20. [Chromium RenderingNG-Architektur](https://developer.chrome.com/docs/chromium/renderingng-architecture)
21. [Mozilla WebRender — Picture Caching](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/)
22. [piet-gpu / Vello — clipping](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)
23. [Lean-Sprachreferenz](https://lean-lang.org/doc/reference/latest/)
24. [Experiment 003 — GPU-Benchmarkrohdaten](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_runs.json)
