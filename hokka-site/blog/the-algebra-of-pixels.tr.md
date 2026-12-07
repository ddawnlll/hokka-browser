# Piksellerin Cebiri

Web render işlemlerini azaltmak ve hangi hesaplamaların kaldırılabileceğini ispatlamak.

Hokka Engineering · 7 Aralık 2026 · Araştırma taslağı

Hokka'nın bellek kullanımını incelerken kısa bir kaydırma testinin tarayıcının fiziksel bellek tüketimini neredeyse üç katına çıkarabildiğini gördük. Bu maliyetin ne kadarının ara görüntülerden kaynaklandığını ve GPU'ya ulaşmadan önce hesaplamanın ne kadarını sadeleştirebileceğimizi öğrenmek istedik.

Üç deney boyunca kaynaştırılmış bir compositor geliştirdik, cebirsel indirgemeler ekledik ve seçili dönüşümleri Lean 4 ile doğruladık. Bilerek indirgenebilir biçimde tasarlanmış, derinliği 16 olan bir test sahnesinde GPU süresi 11.32 ms'den 4.91 ms'ye düştü. Ancak aynı yaklaşım kimi zaman diğer yürütme yollarına yenildi; ilk parametrik prototipimiz ayrıca 125 MiB katsayı dokusu kullandı.

Bu yazı teknikleri, onları destekleyen kanıtları ve formal model ile üretim ortamındaki bir tarayıcı arasındaki eksikleri ele alıyor.

## Compositing işlemlerini neden azaltıyoruz?

İlk araştırmamızda neredeyse boş bir Hokka penceresinin fiziksel bellek tüketimi yaklaşık 101 MiB idi. Kısa bir aktif kaydırma testinde bu değer 290 MiB'ye yaklaştı. Belge küçüktü; onu çevreleyen render ve sunum kaynakları ise değildi. [[1]](https://github.com/ddawnlll/hokka-browser/pull/114)

2560 × 1600 çözünürlükte tek bir RGBA32Float yüzeyin mantıksal boyutu 62.5 MiB'dir. Buna hizalama, sürücü kaynakları ve sunum tamponları dahil değildir. Bazı CSS efektleri ara sonuçlar gerektirir; ancak her ara sonucun tam boyutlu bir doku olarak tutulması gerekmez.

Deney 002'de Spatial Compositing Compiler'ı (SCC) araştırdık. Uygun source-over işlemleri ve izole opaklık gruplarında ara değerleri bir dizi yüzeye yazmak yerine piksel düzeyindeki GPU programında tutuyor.

#### Bir compositing ifadesini değerlendirmenin iki yolu

Çizim: Multipass üç ara yüzey oluşturur; fused hesap uygun değerleri yerel tutup son çıktıyı yazar.

**Şekil 1.** Yürütme modelinin temsili. Gerçek renderer'lar yüzeyleri yeniden kullanabilir, geçişleri birleştirebilir veya önbellekteki çıktıları koruyabilir; fusion her sahne için gerekli değildir.

#### Deneysel renderer'a atfedilen bellek

| İş yükü | Yöntem | Değer (MiB) |
| --- | --- | --- |
| Derinlik 8 | Referans multipass | 595.3 |
| Derinlik 8 | Fused SCC | 281.1 |
| Derinlik 16 | Referans multipass | 808.5 |
| Derinlik 16 | Fused SCC | 281.0 |

**Şekil 2.** Toplam tarayıcı belleği değil, fiziksel bellek tüketimindeki farklar. 2560 × 1600, RGBA32Float, Apple M3 Pro, pil / düşük güç modu açık. Derinlik 16: belirli multipass referansına göre 527.5 MiB daha düşük fark; mantıksal geçici bellek tahsisi 551.39 MiB'den sıfıra düştü. Bu, kaynakları yeniden kullanan optimize edilmiş veya tile-local renderer'lara karşı evrensel bellek avantajı değildir. Kaynak: [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122).

Aynı yaklaşım küçük yüzeylerde kaybedebiliyor. Şebeke gücünde tekrarladığımız deneyde 1280 × 800 RGBA8 sahnesi için optimize edilmiş multipass 0.4151 ms, fused compute ise 0.9867 ms sürdü. Bunun nedenini belirlemek için donanım sayaçlarını henüz ölçmedik. Fusion bir seçimdir, zorunluluk değil. [[5]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)

#### Daha küçük çıktı formatı sonucu tersine çeviriyor

| İş yükü | Yöntem | Değer (ms) |
| --- | --- | --- |
| 1280 × 800 · RGBA8 · derinlik 8 | Optimize multipass | 0.4151 |
| 1280 × 800 · RGBA8 · derinlik 8 | Fused compute | 0.9867 |

**Şekil 3.** Şebeke gücünde tekrarlanan Deney 002'nin medyan GPU süresi. Optimize multipass 2.38× daha hızlı. Önbellek açıklaması bir hipotezdir; GPU sayaçları ölçülmedi. [Kaynak ve yeniden üretim](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md).

## Compositing ve cebir

Bir sonraki adımımız compositing'i yalnızca çizim komutları akışı olarak ele almaktan vazgeçmekti. Önceden çarpılmış (premultiplied) bir source-over katmanı, *L* = (*c*, τ) afin transferiyle temsil edilebilir. Burada *c* önceden çarpılmış renk, τ = 1 − α ise geçirgenliktir. Arka plan *x* üzerindeki etkisi:

TL(x) = c + τx

A, B'nin önündeyken bileşik transfer şöyledir:

A ∘ B = (cA + τAcB, τAτB)

İşlem birleşmelidir, birim elemanı (0, 1)'dir; ancak değişmeli değildir. Çizim sırası korunur. τA = 0 olduğunda opak ön plan arkasındaki tüm katkıyı yutar. Matematik yeni bir blending yasası değil, bilinen Porter–Duff compositing cebirine dayanır. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/)

İzole bir grupta opaklık *a*, çocuklar birleştirildikten sonra uygulanır:

Ga(c, τ) = (ac, 1 − a(1 − τ))

Ga(Gb(X)) = Gab(X)

Bu sayede belirli iç içe işlemleri birleştirebiliriz. Ancak opaklığı rastgele örtüşen çocuklara dağıtamayız. Derleyici dönüşümü uygulamadan önce gerekli koşulları doğrulamalıdır.

#### Grup opaklığı neden her zaman düzleştirilemez?

Çizim: Grup opaklığı yüzde 50 olan iki örtüşen siyah dikdörtgenin kesişimi aynı koyulukta kalır; her dikdörtgene ayrı yüzde 50 uygulamak kesişimi yüzde 75 siyah yapar.

**Şekil 4.** Opaklık yanlış dağıtıldığında örtüşen çocukların kesişimi koyulaşır. Bu bir karşı örnektir, benchmark değildir. Kaynak: [Lean teorem envanteri](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

## Dönüşümlerin doğrulanması

Deney 003, sınırlı bir compositing dilini, referans optimizer'ı, bytecode değerlendirmesini ve sıralı indirgeme ağaçlarını tanımlamak için Lean 4 ve Mathlib'i kullanıyor. Kaydedilen Lean 4.19.0 denetimi, `sorryAx` veya alana özgü özel aksiyom içermeyen 23 deklarasyon listeliyor. [[6]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt) [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md) [[23]](https://lean-lang.org/doc/reference/latest/)

#### Referans derleyici ispatının kapsamı

Çizim: Özgün ve indirgenmiş ifadeler aynı ortamda değerlendirilir. Lean model çıktılarının eşitliğini kontrol eder.

**Şekil 5.** `reduce_sound` teoremi kesin modelde eşitliği ispatlar. Sonlu hassasiyetli implementasyon, layout ve kapsama hesabı bu ispatın dışındadır.

`composeRGBA_assoc`
:   Kesin aritmetikte birleşme özelliği.

`reduce_sound`
:   Referans optimizer'ın semantik koruması.

`exec_compileExpr`
:   Referans bytecode yürütme eşdeğerliği.

`parametric_exact`
:   Tek opaklık için afin çarpanlara ayırma.

`treeEval_eq_evalStack`
:   Sıralı ağaç ve ardışık değerlendirme eşdeğerdir.

`certified_early_exit`
:   Monoton kuantizasyon aralığı teoremi.

```
theorem compose_assoc (a b c : Transfer) :
    compose (compose a b) c =
    compose a (compose b c) := by
  ext <;> simp [compose] <;> ring
```

Bunlar tanımlanan matematiksel modele ilişkin ispatlardır. C/Goose derleyicisinin, Metal shader'ının, floating-point yuvarlamasının veya tüm CSS standardının ispatı değildir. Uzamsal eleme ve bağımlılık temelli atlama dış önkoşullara dayanır; geometrik kapsama ve bu kontrollerin üretim implementasyonu uçtan uca ispatlanmış değildir.

Hatalı bir optimizasyon da bulduk. Önden arkaya bir geçişte kalan geçirgenlik 1/512'nin altındaysa katkının 8 bitlik çıktıyı etkileyemeyecek kadar küçük olduğu düşünülebilir. Ancak 0.4995'e 0.001 eklemek 127/128 yuvarlama sınırını aşar. Bu kestirme geçersizdir.

#### Karşı örnek: küçük bir katkı pikseli değiştirebilir

Çizim: Normalize 0.4995 değeri 127 olur; 0.001 eklemek 0.5000 sınırını aşarak 128 sonucunu verir.

**Şekil 6.** Formal karşı örnek, UNORM8 sınırının yerel modelini kullanır. Gösterimde normalize pozitif değerler en yakına yuvarlanır. Kaynak: [Referans kuantizasyon ispatları](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean).

Geçerli bir alternatif, normalize edilmiş [0, 1] aralığındaki kalan katkı için son kanalı *c* ile *c* + τ arasında sınırlamaktır. Monoton bir kuantizör Q iki uç noktayı aynı koda eşliyorsa aradaki tüm değerler de aynı koda sahiptir:

Q(c) = Q(c + τ) ⇒ Q(c + τu) = Q(c),   0 ≤ u ≤ 1

Gerçek GPU kullanımı konservatif sonlu hassasiyet sınırları, uyumlu çıktı renk hattı ve geçerli kapsama varsayımları gerektirir. İspat bir güvenlik ölçütüdür; her shader'ın bunu doğru uyguladığı iddiası değildir. [[8]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean) [[16]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)

## GPU deneylerinde ne değişti?

AR-SCC, Hokka sahnesini geçici ve indirgenmiş bir plana dönüştürür. Araştırma runner'ı aynı temel fused yürütme yolunu cebirsel indirgemeler kapalı ve açıkken karşılaştırır. Benchmark ayrıca indirgenmiş planı kullanan, tile-local olarak adlandırılan fragment tabanlı bir yol içerir. [[9]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c) [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[11]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)

Apple M3 Pro, 18 GiB; macOS 26.1; şebeke gücü, düşük güç modu kapalı; 7 bağımsız başlatma × 30 kare; RGBA32Float. GPU süreleri tarayıcı kare süreleri değildir.

#### İndirgenebilir grupların değerlendirme maliyeti daha düşük

| İş yükü | Yöntem | Değer (ms) |
| --- | --- | --- |
| Derinlik 8 · indirgenebilir | Orijinal SCC | 5.6211 |
| Derinlik 8 · indirgenebilir | AR-SCC | 2.8785 |
| Derinlik 8 · indirgenebilir | Tile-local | 2.8673 |
| Derinlik 16 · indirgenebilir | Orijinal SCC | 11.3226 |
| Derinlik 16 · indirgenebilir | AR-SCC | 4.9148 |
| Derinlik 16 · indirgenebilir | Tile-local | 5.0528 |
| Derinlik 32 · daha az indirgenebilir | Orijinal SCC | 7.0797 |
| Derinlik 32 · daha az indirgenebilir | AR-SCC | 7.1804 |
| Derinlik 32 · daha az indirgenebilir | Tile-local | 6.9566 |

**Şekil 7.** Uçtan uca kare süresi değil, medyan GPU yürütme süresi (düşük daha iyi). Derinlik 8 ve 16 sahneleri bilerek gereksiz iç içe gruplar içerir; derinlik 32 farklı ve daha az indirgenebilir bir testtir. Orijinal SCC ve AR-SCC aynı fused kernel'i farklı indirgeme bayraklarıyla kullanır. Tile-local, runner'ın fragment yoludur; tüm tile tabanlı renderer'lara karşı bir iddia değildir. Kaynak: [Deney 003 — ham GPU süre özeti](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal benchmark runner'ı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Benchmark sahne üreteci](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py). [Grafik verilerini indir (CSV)](data/experiment-003-summary.csv).

Derinlik 16'da işlem sayısı 96'dan 64'e, GPU süresi 11.3226 ms'den 4.9148 ms'ye düşüyor: indirgenmemiş SCC'ye göre medyanda 2.30× hızlanma. Derinlik 32'de daha az işlem olmasına rağmen yaklaşık %1.4 kayıp var. Uzamsal iş ve shader maliyeti hâlâ önemli.

Süre değişkenliği de önemli. Derinlik 16'da başlatma başına p95 değerlerinin medyanı AR-SCC için 8.4687 ms, tile-local yol için 6.2493 ms. Tile-local karşısındaki küçük medyan avantajı genel üstünlük kanıtlamıyor. [[4]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)

#### Gizli hesapları ortadan kaldırmak

| İş yükü | Yöntem | Değer (ms) |
| --- | --- | --- |
| 100 gizli dikdörtgen | Orijinal SCC | 5.0000 |
| 100 gizli dikdörtgen | AR-SCC | 0.1341 |
| 100 örtüşen dikdörtgen | Orijinal SCC | 4.1416 |
| 100 örtüşen dikdörtgen | AR-SCC | 2.7366 |
| 100 örtüşen dikdörtgen | Tile-local | 2.5265 |

**Şekil 8.** Occlusion testinde bilerek aynı boyutta 100 gizli dikdörtgen bulunur. Sabit katlama ve occlusion birlikte 101 işlemi bire indirir; 37.3× oranı indirgenmemiş SCC'ye göredir, olgun bir tarayıcının occlusion implementasyonuna değil. Kaynak: [Deney 003 — ham GPU süre özeti](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Benchmark sahne üreteci](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Önemli nokta: derinlik 8 ve 16 AR-SCC testlerinde fiziksel bellek farkı orijinal SCC ile aynıdır: 305.1 MiB. Occlusion senaryosu da 164.2 MiB'de kalır. Yeni cebirsel geçiş bu yapılandırmalarda ek bellek tasarrufu değil, hesaplama azalması göstermiştir.

Runner, başlangıç opaklığında seçilen 129 pikseli üretilen planın CPU değerlendiricisiyle karşılaştırır. Bu sınırlı backend eşdeğerliği sağlar; tek başına her hatalı derleyici dönüşümünü tespit edemez veya animasyon boyunca tam görüntü eşdeğerliğini kanıtlayamaz. Proje ayrıca 10 yerel WPT tarzı test ve 20 seed'li diferansiyel testin geçtiğini bildiriyor; upstream WPT'nin tamamının geçtiğini değil. [[10]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m) [[17]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)

## Yalnızca bir parametre değiştiğinde

İzole bir grubun içeriği sabit, yalnızca opaklığı *a* değişiyor olsun. A üst katmanları, G grubu ve B alttaki hesaplanmış arka planı temsil etsin. O halde:

F(a) = cA + τA[acG + (1 − aαG)B]

F(a) = K + aV

Burada K = cA + τAB ve V = τA(cG − αGB). K ve V hazır olduğunda piksel başına ifade artık orijinal grup derinliğini dolaşmaz. Matematiksel eşdeğerlik Lean ile doğrulanmıştır. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### Parametrik değerlendirme GPU süresi için bellek harcıyor

| İş yükü | Yöntem | Değer (ms) |
| --- | --- | --- |
| GPU süresi · derinlik 32 | AR-SCC | 7.0453 |
| GPU süresi · derinlik 32 | Parametrik | 2.1654 |

| İş yükü | Yöntem | Değer (MiB) |
| --- | --- | --- |
| Fiziksel bellek farkı | AR-SCC | 305.1 |
| Fiziksel bellek farkı | Parametrik | 434.2 |

**Şekil 9.** Bildirilen kare başına 3.25× süre oranı ve yalnızca GPU için dört karelik başabaş noktası keşif niteliğindedir: ölçüm sırasında sadece parametrik yol opaklığı değiştirdi ve optimize edilmiş retained-compositing animasyon referansı yoktu. Ölçülen ek fiziksel bellek farkı 129.1 MiB'dir. Kaynak: [Deney 003 — ham GPU süre özeti](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Metal benchmark runner'ı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m), [Benchmark sahne üreteci](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py).

Yoğun K ve V dokuları SCC'yi motive eden kaynak maliyetini geri getiriyor. Kompakt uzamsal katsayı gösterimi bir sonraki hipotezimiz, henüz bir sonuç değil. Aynı katsayılara sahip bölgeleri her pikselde aynı değerleri saklamak yerine bir kez temsil etmek istiyoruz.

#### Araştırmak istediğimiz temsil

Çizim: Yoğun katsayı çiftleri her pikselde yinelenen değerleri saklar. Uzamsal temsil üç çiftin üç bölgede paylaşılmasını sağlayabilir.

**Temsili veri boyutu:** 2560 × 1600 çözünürlükte piksel başına iki RGBA32Float katsayısı 125 MiB tutar. 1,000 farklı bölge programı 32 byte'lık birer çift paylaşabilseydi, bu çiftler geometri, erişim ve önbellek maliyetleri hariç 31.25 KiB tutardı.

**Şekil 10.** Yalnızca temsili ham veri boyutu hesabı. Her bölgenin tek bir çiftle temsil edildiğini varsayar; geometri, arama indeksleri, bölge metadata'sı, geçişler, önbellekler, çıktı tamponu ve sürücü belleği hariçtir. Henüz seyrek implementasyon veya ölçülen tasarruf yoktur.

## Sıralı bileşimin güncellenmesi

Birleşmeli işlem sıralı bir indirgeme ağacına olanak verir. Ara transferler saklanırsa bir yaprak güncellendiğinde yalnızca onun üst düğümleri yeniden hesaplanır. Referans ağacın ardışık bileşimle eşdeğerliği Lean'de doğrulanmıştır. [[7]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)

#### Sıralı indirgeme ağacı

Çizim: Sıralı dengeli indirgeme ağacında sekiz yaprak; altıncı yaprağın değişmesi yalnızca üç üst düğümü günceller.

**512 yaprak:** bir yaprak güncellemesinden sonra 511 ardışık birleştirmeye karşı 9 üst düğüm birleştirmesi. Bu bir işlem sayısıdır, tam kare süresi değil.

**Şekil 11.** 512 noktasal operatörlü dengeli ağaç, C prototipindeki 50 rastgele yaprak güncellemesinin her birinde dokuz birleştirme kullandı; gözlenen FP32 sapması 10⁻⁵ altındaydı. Diyagram okunabilirlik için sekiz yaprak gösteriyor. Sayılara uzamsal indeksleme, piksel değerlendirmesi ve depolama dahil değildir. Kaynak: [Deney 003 — ham GPU süre özeti](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt), [Lean teorem envanteri](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md).

Bu seyrek güncellemeler için bir fırsattır; ölçülmüş 56.8× rendering hızlanması değildir. Veri yapısının sınırlı bellekle rastgele 2B bölgelere genişletilmesi henüz çözülmedi.

## Tarayıcı belleği hakkında bildiklerimiz

Hokka, Safari, Chrome ve Firefox'ta iki yerel HTML testinin fiziksel bellek anlık ölçümlerini aldık. Sonuçlar mevcut ürünün bellek tüketimini anlamaya yardımcı oluyor ancak eşdeğer render işi yapıldığını kanıtlamıyor.

#### Dört tarayıcının keşif amaçlı bellek ölçümleri

| İş yükü | Yöntem | Değer (MiB) |
| --- | --- | --- |
| İç içe opaklık testi | Hokka | 102.64 |
| İç içe opaklık testi | Safari | 244.88 |
| İç içe opaklık testi | Chrome | 459.79 |
| İç içe opaklık testi | Firefox | 918.65 |
| Kaydırılabilir test · aktif scroll yok | Hokka | 103.81 |
| Kaydırılabilir test · aktif scroll yok | Safari | 409.32 |
| Kaydırılabilir test · aktif scroll yok | Chrome | 481.54 |
| Kaydırılabilir test · aktif scroll yok | Firefox | 836.70 |

**Şekil 12.** Fiziksel bellek medyanları, 7 dönüşümlü başlatma, şebeke gücü. Hokka tek süreçlidir; Safari, Chrome ve Firefox birden çok süreç ve güvenlik sınırı kullanır. Harness eşit viewport veya görsel çıktıyı doğrulamaz ve aktif kaydırma hareketi uygulamaz. Bunlar anlık ölçümlerdir, kaydırma performans testi değil. Kaynak: [Tarayıcı ölçüm harness'ı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py), [Tarayıcı bellek raporu](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md).

Hokka'nın deneysel Metal kernel'leri henüz canlı pencere swapchain'ine bağlı değil. Uygulama indirgenmiş CPU planını CoreGraphics ile, gerektiğinde fallback kullanarak yürütüyor. Dolayısıyla tarayıcı ölçümleri GPU AR-SCC'ye atfedilemez. Harness ayrıca başarısız bellek sorgularını sıfır olarak kaydediyor; bu da karşılaştırmanın keşif niteliğinde görülmesi için başka bir neden. [[12]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py) [[15]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)

Modern motorlar retained compositing, occlusion ve kaynak yeniden kullanımını uzun süredir optimize ediyor. Chromium RenderingNG, Firefox WebRender ve Vello'nun GPU çalışmaları ilgili önceki araştırmalardır. Dünyada ilk olduğumuz yönünde bir iddiamız yok. Araştırma katkımız açık compositing semantiğini, seçili Lean ispatlarını ve ölçülen yürütme stratejilerini Hokka'da bütünleştirmektir. [[18]](https://doi.org/10.1145/800031.808606) [[19]](https://www.w3.org/TR/compositing-1/) [[20]](https://developer.chrome.com/docs/chromium/renderingng-architecture) [[21]](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/) [[22]](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)

## Henüz ölçülmesi gerekenler

Şu ana kadarki en güçlü sonucumuz, seçili gereksiz hesapların kesin referans semantiğini değiştirmeden indirgenebilmesi ve ortaya çıkan GPU programının ölçülebilir biçimde daha ucuz olabilmesidir. Sonraki soru bu kazanımların tam render hattında korunup korunmayacağı.

### GPU işini azaltmak

Bilerek indirgenebilir derinlik 8 ve 16 testlerinde medyan GPU süresinde 1.95–2.30× hızlanma ölçtük. Bağımsız ve önceden kullanılmamış iş yükleri ile optimize edilmiş retained baseline'lar kullanarak gerçekçi sayfalarda bu indirgemelerin ne sıklıkla gerçekleştiğini öğrenmeliyiz.

### Katsayı belleğini azaltmak

Geometri elverdiğinde uzamsal paylaşım yoğun K/V depolamasının yerini alabilir. Bu tasarrufu ölçmedik. Kullanılabilir bir implementasyon indeks, invalidation, önbellek ve fallback maliyetlerini hesaba katmalıdır.

### Kare akıcılığı ve enerji

Noktasal ağaç güncellemeleri logaritmik sayıda birleştirme gerektiriyor ancak uçtan uca uzamsal güncellemeler ölçülmedi. Daha az ara tahsis trafik veya enerjiyi de azaltabilir; bu iddialar için donanım sayaçları ve enerji ölçümleri gerekiyor.

Adaptive planner da açık bir konu: bildirilen 3/4 seçim, görülmemiş iş yüklerinde çalışan bir planner'ın tahmini değil, değerlendirme script'ine elle yazılmış seçimlerdir. Gerçek kararları ve en iyi stratejiye göre kayıplarını açık bellek ve doğruluk sınırları altında ölçmeliyiz. [[14]](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)

Tarayıcı düzeyinde kazanım iddia etmeden önce canlı GPU entegrasyonu, upstream WPT kapsamı, tam görüntü ve animasyon eşdeğerliği kontrolleri, eşit viewport'lar, doğrulanmış aktif girdi hareketleri ve güvenilir süreç atfı gerekiyor. Sayısal doğruluk, kesin cebiri sonlu hassasiyetli implementasyona bağlamalıdır.

Üç deney bizi bellek atfından GPU-yerel yürütmeye, oradan formal olarak kontrol edilen indirgemelere sahip bir compositing diline taşıdı. Kalan zorluk bu matematiği gerçek bir tarayıcı için yeterince kompakt tutmak.

## Kaynaklar ve yeniden üretim

Aşağıdaki tüm Hokka ölçüm ve ispat bağlantıları özgün araştırmayı veya sabitlenmiş Deney 003 commit'ini (`20ea01d`) işaret eder. Grafikler raporlanan sonuçları kullanır; bu makale için bağımsız olarak yeniden çalıştırılmadılar.

1. [Experiment 001 — Rendering Investigation](https://github.com/ddawnlll/hokka-browser/pull/114)
2. [Experiment 002 — Pixels as Programs](https://github.com/ddawnlll/hokka-browser/pull/122)
3. [Experiment 003 — The Algebra of Pixels](https://github.com/ddawnlll/hokka-browser/pull/123)
4. [Deney 003 — ham GPU süre özeti](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_summary.txt)
5. [Deney 002'nin şebeke gücünde tekrarı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/EXPERIMENT_002_COMPARISON.md)
6. [Lean ispat ve aksiyom denetimi (ham)](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/proof-audit.txt)
7. [Lean teorem envanteri](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/THEOREMS.md)
8. [Referans kuantizasyon ispatları](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/formal/ARSC/Quantization.lean)
9. [CPU derleyici implementasyonu](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/host/ar_scc.c)
10. [Metal benchmark runner'ı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/engine/ar_scc_runner.m)
11. [Benchmark sahne üreteci](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/run_benchmarks_003.py)
12. [Tarayıcı ölçüm harness'ı](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/browser/run_browsers_003.py)
13. [Tarayıcı bellek raporu](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CROSS_BROWSER.md)
14. [Planner değerlendirme script'i](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/research/rendering-003/benchmarks/eval_planner.py)
15. [Bağımsız inceleme](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/INDEPENDENT_REVIEW.md)
16. [Sayısal hata analizi](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/NUMERICAL_ERROR.md)
17. [Doğruluk raporu](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/CORRECTNESS.md)
18. [Porter & Duff, Compositing Digital Images (1984)](https://doi.org/10.1145/800031.808606)
19. [W3C Compositing and Blending Level 1](https://www.w3.org/TR/compositing-1/)
20. [Chromium RenderingNG mimarisi](https://developer.chrome.com/docs/chromium/renderingng-architecture)
21. [Mozilla WebRender — Picture Caching](https://mozillagfx.wordpress.com/2018/11/02/webrender-picture-caching/)
22. [piet-gpu / Vello — clipping](https://raphlinus.github.io/rust/graphics/gpu/2022/02/24/piet-gpu-clipping.html)
23. [Lean dil referansı](https://lean-lang.org/doc/reference/latest/)
24. [Deney 003 — ham GPU benchmark çalıştırmaları](https://github.com/ddawnlll/hokka-browser/blob/20ea01de50db378c933751ebe766a193a3aeb5d0/docs/research/rendering-003/raw/bench_003_runs.json)
