# Değişimin Cebiri

*En hızlı piksel, yeniden çizmediğimiz pikseldir.*

12 Aralık 2026 · Hokka Engineering

## Yanlış şeyi hızlandırıyorduk

Uzun bir makaleyi kaydırırken harfler başka harflere dönüşmez. Sayfanın büyük bölümü yalnızca yukarı kayar. Buna rağmen önceki renderer'ımız görünür sayfanın tamamını yeniden çizip GPU'ya tekrar aktarabiliyordu. Doğru işi, gerekenden çok daha sık yapıyorduk.

Piksellerin Cebiri araştırmasında bir pikseli daha az compositing işlemiyle hesaplayıp hesaplayamayacağımızı sorduk. Özellikle iç içe opacity grupları içeren sentetik sahnelerde yararlı dönüşümler bulduk. Metin ağırlıklı sayfalarda ise bu indirgemelerin uygulanabileceği yerler azdı. Cebir işe yaramaz değildi; web'in büyük bir bölümü için yanlış darboğaza bakıyorduk.

Deney 008 farklı bir soru soruyor: Hangi pikselleri hesaplamamız gerçekten gerekiyor? Damage tracking, grafik dünyasında bilinen bir teknik. Bizim araştırmamız bunun Hokka'da ne kadar küçük, öngörülebilir ve doğrulanabilir biçimde uygulanabileceği üzerine.

## Önceki kare de bir bilgi kaynağı

Bir butonun sayfanın bir tarafından diğerine taşındığını düşünün. Yalnızca yeni konumunu çizmek eski butonu ekranda bırakır. Hem eski hem yeni görsel sınırlar önemlidir. Clip, çizim sırası, harflerin kutu dışına taşması ve kapsayan compositing grupları da hesaba katılmalıdır.

Gerçekte değişen piksellerin kümesine D diyelim. D'yi tam olarak bulmak için iki kareyi de hesaplamak gerekir; bu da amacımıza ters düşer. Bunun yerine D'yi kapsayan muhafazakâr bir D̂ bölgesi hesaplıyoruz. Önceki görüntü geçerliyse bu bölgenin dışı korunabilir. İçinde ise yalnızca değişen nesneyi değil, katkı yapan bütün öğeleri özgün çizim sırasıyla çiziyoruz.

Kaydırma bunun en iyi örneklerinden biri. Fiziksel piksel cinsinden tam sayı öteleme ve uyumlu rasterization koşullarında önceki görüntünün örtüşen bölümünü taşıyıp açılan şeridi çizebiliyoruz. Kesirli hareket, değişen bağımlılıklar veya geçersiz bir yüzey tam çizim gerektirebilir. Yeni alınan swapchain görüntüsünün eski kareyi içerdiğini varsaymıyoruz.

D ⊆ D̂

## Mac üzerinde ne değişti?

Apple M3 Pro üzerinde Hokka'nın native uygulamasında tam çizim ile artımlı çizimi karşılaştırdık. Uzun dokümanla yapılan 60 saniyelik kaydırma deneyinde artımlı yol, başlangıç yönteminin çizdiği piksel sayısının yalnızca %3,1'ini çizdi. Süreç enerjisi 97,85 J'den 19,96 J'ye düştü: bu izde %79,6 azalma.

Sohbet uygulaması fixture'ında CoreGraphics ablation, rendering süresini 2,127 ms'den 0,526 ms'ye, süreç enerjisini 2.802 mJ'den 556 mJ'ye düşürdü. WebGPU opacity animasyonunda damage ve AR-SCC birlikte GPU süresini 58,41 ms'den 7,76 ms'ye indirdi. Yalnızca damage ile 7,86 ms elde edildi: kazancın büyük kısmı piksel başına ifadeyi sadeleştirmekten değil, daha az çizmekten geldi.

Bunlar Hokka'nın kendi içinde, sabitlenmiş fixture'larla yapılan ilk v1 deneyinin sonuçlarıdır. Temel ablation her konfigürasyon için yedi kez çalıştırıldı. Tarayıcının toplam CPU kullanımını, pil ömrünü veya Chrome ve Firefox'a üstünlüğü göstermezler.

## Değişikliği aramak da pahalı olabilir

İlk implementasyon kendi içinde de israf yapıyordu. Ekran dışında kalan metinlerin hash'ini alıyor, sahne öğelerini listedeki konumlarına göre karşılaştırıyordu. Araya yeni bir öğe eklemek sonraki öğelerin tümünü değişmiş gibi gösterebiliyordu. Uzun belgeler snapshot kapasitesini aşınca tam çizime dönüyordu.

V2 yalnızca görünür çizim token'larını saklıyor, metni sekizer byte işliyor ve sınırlı arama ile token'ları çizim sırasını koruyarak eşleştiriyor. Seçim ve DevTools vurguları da overlay token'ı oluyor. On altı dikdörtgenlik sabit liste, birleştirme sonucu oluşan ek çizim maliyeti makul olduğunda bölgeleri birleştiriyor. Tracker 64.040 byte; analizde yaklaşık 22 KiB geçici stack kullanılıyor ve analyzer heap allocation yapmıyor.

Linux referans painter'ında uzun doküman analizi 76,0 mikrosaniyeden 8,8 mikrosaniyeye indi. Metin seçimi sırasında çizilen alan %100'den %1,4'e düştü. Tam piksel kadar taşınan içeriği kopyalama fikri de denendi; native renderer'larda hâlâ kapalı. Bu sonuçlar Mac'teki v1 enerji ölçümlerinden ayrıdır.

| İş yükü | Analiz süresi (µs) | Çizilen alan, v1 → v2 |
|---|---:|---:|
| Wikipedia TR | 54.3 → 17.6 | 9.0% → 9.0% |
| Long document / Uzun doküman / Langes Dokument | 76.0 → 8.8 | 9.0% → 9.0% |
| Selection / Seçim / Auswahl | 35.5 → 9.6 | 100% → 1.4% |
| 2,401 items / öğe / Elemente | — → 26.7 | 100% → 9.0% |
| 64 cells / hücre / Zellen | 3.1 → 5.7 | 100% → 20.7% |

Linux x86-64 VM; 1020 × 800, ölçek 1; iş yükü başına 24 kare, kare başına beş analiz geçişinin medyanı. İnceleme sonrası düzeltmelerden önceki v2 sonuçlarıdır; native GPU süreleri değildir.

## Önce doğruluk, sonra hız

Eski pikseller ekranda kalıyorsa hızlı bir renderer'ın anlamı yok. Lean, v1'in soyut modelinde artımlı güncelleme teoremi ve güvensiz kuralların karşı örnekleri dahil 29 deklarasyonu doğruladı. İlk v1 testlerinde 14.126 geçişte, v2 Linux harness'inde 27.000 rastgele karede byte uyuşmazlığı raporlanmadı.

Bu sonuçların sınırları var. İspatlar modellenen semantiği kapsar; tüm C kodunu, CSS'i ya da GPU donanımını değil. Yuvarlanan 8-bit alpha compositing genel durumda birleşmeli değildir. Token hash'leri çakışabilir; v2 eşleştirme kuralları henüz Lean kernel'ında doğrulanmadı.

Bağımsız inceleme gerçek hatalar buldu: harflerin aşağı taşan kısımları atlanabiliyor ve kayan nokta koordinatları kaydırma sırasında bir satır hatasına yol açabiliyordu. Düzeltmeler sınırları genişletti ve modellenen piksel kenarları tam ötelenemiyorsa yeniden kullanımı reddetti. Düzeltme sonrası Mac harness'inde 58 canlı sahne adımında uyuşmazlık görülmedi. Güvenlik kontrolü bazı kaydırma fixture'larında çizilen alanı %9,0'dan %12,9'a çıkardı. Bu bedeli kabul ediyoruz; tüm antialiasing'li CoreGraphics çıktısının bit eşitliğini iddia etmiyoruz.

## Daha az iş yapmanın maliyeti

Pikselleri saklamak ücretsiz değil. İlk Metal UMA deneyinde ek viewport yüzeyi tepe fiziksel bellek tüketimini 12,1–15,3 MiB artırdı. Damage analizi de zaman alıyor. Ekranın büyük kısmı değişiyorsa tam çizim daha ekonomik; v1 ölçümlerinden hareketle %40 muhafazakâr fallback eşiği kullanıyoruz. İlk deneyde global reflow ve tam ekran animasyonu gerileme gösterdi.

Implementasyon merge edildi; ancak damage rendering deneysel ve isteğe bağlı (HOKKA_DAMAGE=1). Native Windows ve Linux shell doğrulaması ile karşılaştırılabilir native v2 enerji sonuçları kaynak gösterilen deneylerde eksik. V1 benchmark matrisinin tamamı birleşik son kod üzerinde yeniden çalıştırılmadı.

Sıradaki soru gereksiz analizi de nasıl kaldıracağımız. Güvenilir bir scene revision sinyali sahne değişmediğinde yardımcı olabilir. Bu gelecek çalışma yönüdür, ölçülmüş bir kazanım değil.

## Daha az iş

Piksellerin Cebiri ile Değişimin Cebiri birbirini tamamlıyor. Biri gerekli pikseli daha ekonomik hesaplamayı, diğeri o pikseli tekrar hesaplamanın gerekli olup olmadığını sorguluyor. İkisi de ikinci bir scene graph veya yeni tarayıcı mimarisi gerektirmiyor.

Hokka için ilerleme yalnızca daha yüksek kare hızı değildir. Aynı görsel sonucu daha az hesaplamayla üretebilmek; bellek, doğruluk ve enerji maliyetlerini açıkça gösterebilmektir. Daha hızlı çizmekten önce, daha az çizmeyi tercih ediyoruz.

## Kaynaklar ve tekrarlama

- [Experiment 008 — PR #215](https://github.com/ddawnlll/hokka-browser/pull/215)
- [Damage v2 — PR #216](https://github.com/ddawnlll/hokka-browser/pull/216)
- [Experiment 008 v1 — results](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/RESULTS.md)
- [Damage v2 — results & post-review fixes](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/docs/research/rendering-008/DAMAGE_V2.md)
- [Lean audit (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/PROOF_AUDIT.md)
- [Reproduction (v1)](https://github.com/ddawnlll/hokka-browser/blob/64c2e1064d64e4a3acd8f743f028aaea93689cac/docs/research/rendering-008/REPRODUCE.md)
- [Implementation](https://github.com/ddawnlll/hokka-browser/blob/ed08e4b73cc23048eeddd8e6fffb8c79b8cb1256/host/damage.c)
