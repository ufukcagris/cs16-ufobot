# Counter-Strike 1.6 — ufoBot Türkçe Sürüm

**Mac ve Android'de çalışan, baştan sona Türkçe, Türk oyuncular için hazırlanmış Counter-Strike 1.6.**

Botlar artık sessiz, robot gibi dolaşan hedefler değil: Türkçe yazışıyorlar, Türkçe konuşuyorlar,
düşmanı gördükleri yeri haritadaki adıyla söylüyorlar ("Dark'ta biri var!", "Bombacı Dark'ta!"), takımca para biriktirip
eco oynuyorlar, fakir takım arkadaşına silah atıyorlar ve insan gibi hata yapıyorlar.
Hepsinin arkasında bu repoda yazılan **ufoBot** var.

## 📥 İndir

Kurulum dosyaları repodaki **[Releases](../../releases/latest)** sayfasında:

| Cihaz | Dosya | Not |
|---|---|---|
| 🍎 Mac (Apple Silicon, M1 ve sonrası) | `Counter-Strike.dmg` | macOS 11+ |
| 🤖 Android (64-bit) | `Counter-Strike.apk` | Android 5+ |

### Mac kurulumu

1. `Counter-Strike.dmg` dosyasını aç, **Counter-Strike**'ı **Uygulamalar** klasörüne sürükle.
2. İlk açılışta macOS **"Counter-Strike" Açılmadı** uyarısı verir. **Bitti**'ye bas, sonra
   Terminal'i açıp bir kere şunu çalıştır:
   ```sh
   xattr -dr com.apple.quarantine /Applications/Counter-Strike.app
   ```
   (Alternatif: **Sistem Ayarları → Gizlilik ve Güvenlik** sayfasının altındaki **Yine de Aç** düğmesi.)
3. Uygulamayı tekrar aç ve oyna.

### Android kurulumu

1. Telefondan Releases sayfasını aç, `Counter-Strike.apk`'yı indir.
2. İndirilen dosyaya dokun. Telefon "bilinmeyen kaynaklar" izni isterse tarayıcına bu izni ver.
3. İlk açılışta oyun dosyaları telefona açılır (bir-iki dakika sürer, ~1 GB boş alan lazım),
   sonraki açılışlar doğrudan oyuna girer.

## 🤖 ufoBot neler yapıyor?

### Türkçe konuşan botlar
- **Sesli konuşma:** 160'tan fazla Türkçe ses kaydı. "Kolla beni!", "Bomba kurulu!", "Temiz!",
  "Öne sen geç." — telsiz komutları ve bot sohbetleri tamamen Türkçe, farklı ses tonlarıyla.
- **Harita konumu söyleme:** de_dust2 ve de_inferno'da botlar düşmanı, duydukları sesi ve kurulan
  bombayı bölge adıyla bildiriyor (Dark, Şort, Pit, Ket, İksbaks, T Base…). "Gidiyorum" diyen bot kendi
  yerini değil gideceği yeri söylüyor.
- **Tepki süresi:** Sesli cevaplar insan gibi kısa bir gecikmeyle geliyor, round bittikten sonra
  "düşman görüldü" gibi saçma bilgiler verilmiyor, kazanan takım kutluyor.
- **Chat:** Duruma göre yazışma: öldüğünde, adam vurduğunda, round sonunda, takım arkadaşı vurunca.
  Aynı cümleyi tekrarlamıyor, nickleri oyuncular gibi yazıyor. 140 Türkçe bot ismi.

### Adil ve insansı oyun
- Duvar arkasını bilme, her şeyi görme gibi **bilgi hileleri kapatıldı.** Botlar sadece gördüğünü
  ve duyduğunu biliyor.
- **İnsansı nişan**, gerçekçi refleksler ve bilerek yapılan küçük hatalar.
- **Takım ekonomisi:** full buy / force buy / eco kararları takımca veriliyor, parası olan fakir
  arkadaşına silah bırakıyor.
- **Rehine kurtarma:** Rehineleri kurtarma bölgesine gerçekten götürüyorlar.

### Daha iyi hareket
- Takılma algılama, merdiven sırası, kapı bekleme, eğilerek geçilen tünellerde çömelme.
- Yol bulmada donma ve takılma hataları düzeltildi.

## 🇹🇷 Tamamen Türkçe oyun
- Menüler, oyun içi yazılar, bot menüsü ve yükleme ekranı Türkçe.
- **Türkçe karakterler (ç, ğ, ı, ö, ş, ü) doğru görünüyor:** motor, istemci ve fontlar cp1254 için yamalandı.

## 📱 Android'e özel
- Dokunmatik kontroller açık gelir: sol başparmakta ateş, sağda şarjör değiştirme.
- **BOT** tuşu ufoBot menüsünü açar, **Q** tuşu son silaha döner.
- Telefon ekranı için daha parlak görüntü, yeni başlayanlar için kolay botlar.

## 🗺️ Haritalar
de_dust2, de_inferno, de_nuke, de_train, de_aztec, de_dust, de_cbble, de_vertigo, de_prodigy,
de_piranesi, de_chateau, de_storm, de_survivor, de_torn, de_airstrip, cs_assault, cs_italy,
cs_office, cs_militia, cs_estate, cs_havana, cs_siege, cs_backalley, cs_747, as_oilrig —
hepsinde botların yol haritası hazır.

## 🎮 Oyun içi ayarlar

Konsoldan (`~`) veya `cstrike/addons/ufobot/conf/ufobot.cfg` dosyasından:

| Ayar | Ne yapar |
|---|---|
| `ufo_difficulty 0-4` | Bot zorluğu (0 çaylak, 4 uzman) |
| `ufo_quota N` | Oyundaki bot sayısı |
| `ufo_chat 0/1` | Bot yazışmaları |
| `ufo_voice_delay 1.0` | Sesli cevap gecikmesi (saniye) |
| `ufo_aim_humanize 0/1` | İnsansı nişan |
| `ufo_human_mistakes 0/1` | Botların bilerek hata yapması |

Bot menüsü: **-** tuşu (Mac, Türkçe klavye) veya **BOT** tuşu (Android).

## 🛠️ Kaynaktan derleme

Bu repo ufoBot'un kaynak kodu ve paketleme araçlarıdır.

```sh
git clone --recursive https://github.com/ufukcagris/cs16-ufobot
tools/macos/build.sh     # Counter-Strike.app + Counter-Strike.dmg
tools/android/build.sh   # tek dosya Counter-Strike.apk (--install ile bağlı telefona kurar)
```

- Mac: Xcode komut satırı araçları, cmake, Homebrew `sdl2-compat` ve `freetype`.
- Android: Android komut satırı araçları (`ndk;29.0.14206865`, `cmake;3.22.1`) ve Android Studio JDK.
- Motor ([Xash3D FWGS](https://github.com/FWGS/xash3d-fwgs)), istemci
  ([cs16-client](https://github.com/Velaron/cs16-client)) ve sunucu
  ([ReGameDLL_CS](https://github.com/Velaron/ReGameDLL_CS)) için yaptığımız değişiklikler
  [`patches/`](patches/) klasöründe.
- Türkçe ses ve konum araçları `tools/` altında.

## Lisans

ufoBot, PODBot/YaPB tabanlıdır; orijinal telif bildirimi için [LICENSE](LICENSE).
Motor, istemci ve sunucu kendi lisanslarıyla (GPL) dağıtılır. Counter-Strike, Valve Corporation'ın
ticari markasıdır; bu proje Valve ile bağlantılı değildir.
