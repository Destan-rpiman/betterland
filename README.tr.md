# Betterland

[English](README.md) · **Türkçe**

Betterland, Hyprland 0.57.2’ye dosyalar ve program kısayolları için bir masaüstü ve aranabilir bir pencere görünümü ekler. Pencereler otomatik döşenir. Fare masaüstünde sabit kalsa bile klavye odağı yeni pencereye geçer. Uygulamaların kendi başlık düğmeleri korunur, ekstra başlık çubuğu eklenmez.

## Kısayollar

| Tuş | İşlev |
| --- | --- |
| Win + Q / Win + E | Kitty’yi / Dolphin’i açar |
| Win + C veya Alt + F4 | Odaktaki uygulamadan kapanmasını ister |
| Win + H | Pencereyi gizler ve boşalan alanı diğer pencerelere verir |
| Win + Tab | Tüm çalışma alanlarındaki pencereleri gösterir, küçültülenleri geri getirir |
| Win + V | Yüzen pencere ile döşeli pencere arasında geçiş yapar |
| Win + sol / sağ tuşla sürükleme | Pencereyi taşır / boyutlandırır |
| Win + 1…0 | 1 ile 10 arasındaki çalışma alanlarına geçer |
| Win + Shift + 1…0 | Pencereyi ilgili çalışma alanına taşır |

Pencere görünümünde program adını veya başlıktan bir kelimeyi yaz. Tab veya oklarla seçip Enter’a bas. Esc görünümü kapatır. Üstteki numaralar doğrudan çalışma alanına geçer. Önizlemeler bellekte tutulur. `no_screen_share` işaretli pencerelerde simge gösterilir.

Standart pencere isteklerini gönderen uygulamalarda **_** pencereyi gizler, **□** yüzen ve döşeli düzen arasında geçiş yapar. **×** uygulamanın kendi kapatma davranışını kullanır. Kendi düğmelerini veya sistem tepsisini yöneten uygulamalarda yukarıdaki kısayolları kullanabilirsin. Uygulama kapanmadan önce kaydetmeni isteyebilir.

Kitty, Konsole, Alacritty ve foot şeffaf arka planla da kenarlıklarını ve kısayollarını korur. Şeffaf bir katman odaktayken pencere kısayolları ve Win ile sürükleme, aynı ekran ve çalışma alanında imlecin altında kalan uygun pencereye gider. Arkada uygun pencere yoksa işlem yapılmaz. Algılama yüzey opaklığından ve küçük alfa örneklerinden yararlanır. Pencere kuralında `+masa-opaque` veya `+masa-transparent` etiketiyle bu davranışı değiştirebilirsin.

## Masaüstü

- Boş alana sağ tıkla, **Program ekle…** seçeneğinden yüklü uygulamalarda ara. Kısayol eklerken aynı adlı dosya korunur.
- Çift tıklayarak aç, boş alanda sürükleyerek yuvarlatılmış kutuyla seçim yap veya simgeleri taşı. F2 yeniden adlandırır, F5 yeniler, Ctrl+H gizli dosyaları gösterir.
- **Dosya Yöneticisi** ev klasörünü açar. Masaüstündeki öğeyi **Çöp Kutusu** üzerine sürükle veya Delete tuşuna bas ve işlemi onayla. Geri almak için Çöp Kutusu’nu Dolphin ile aç.
- Masaüstü menüsünden **Switch to English** ile İngilizceye geçebilirsin. Dil ve simge konumları `~/.config/hypr-masa/yerlesim.ini` dosyasına kaydedilir. Başlangıç dili `BETTERLAND_LANG=tr` veya `en` ile seçilir. `BETTERLAND_OUTPUT` yeni simgelerin yerleştirileceği ekranı belirler.

## Derleme

[Hyprland 0.57.2 kaynak bağımlılıklarını](https://github.com/hyprwm/Hyprland/blob/v0.57.2/CMakeLists.txt), C++26 destekli bir derleyiciyi, Git, CMake 3.30+ ve Ninja’yı hazırla. Masaüstü için ayrıca Qt 6 Widgets, Network, Concurrent ve Wayland, LayerShellQt, KF6 KIO, KF6 Service, pkg-config, wayland-client ve wayland-scanner gerekir. Çalışma sırasında `hyprctl`, `kioclient`, Dolphin ve `notify-send` kullanılır. Örnek ayarlar Kitty’yi, Breeze simgelerini ve siyah Bibata Modern Classic imlecini kullanır. Waybar ve Dunst isteğe bağlıdır.

```sh
./build.sh prepare
./tests/check.sh
JOBS=1 ./build.sh
```

`prepare`, [BASE](BASE) içindeki sürümü doğrular, yamayı `build/Hyprland` içine uygular ve alt modülleri indirir. İlk derlemede kaynaklar ve bağımlılıklar için internet gerekir. Gerekirse `GLAZE_SOURCE_DIR` ile yerel Glaze v7.2.0 kaynak dizinini gösterebilirsin. Sadece bir bileşen için `./build.sh desktop` veya `./build.sh wm` çalıştır. Çıktılar `build/desktop/hypr-masa` ve `build/wm/Hyprland` dosyalarıdır. Derleme, kurulu pencere yöneticine ve açık oturumuna dokunmaz.

## Deneme ve geri dönüş

1. Mevcut Hyprland ayarlarını yedekle ve çalışan oturum seçeneğini koru. Hyprland 0.57.2 ile uyumlu çalışma zamanı bileşenlerini kullan. Ekran başına `overscan_t`, `overscan_b`, `overscan_l` ve `overscan_r` değerleri de desteklenir.
2. Masaüstünü `cmake --install build/desktop --prefix "$HOME/.local"` ile kur. Oturumun `~/.local/bin/hypr-masa` ve `hyprctl` dosyalarını bulabildiğini kontrol et. Ayrı bir deneme oturumunda yamalı `build/wm/Hyprland` dosyasını seç.
3. [betterland.lua](config/betterland.lua) dosyasını incele, çakışan kısayolları birleştir, dosyayı `hyprland.lua` yanına kopyala ve `require("betterland")` ile yükle. İstersen örnekten dili ve ekranı ayarla. İsteğe bağlı [çalışma alanı şeridini](config/waybar.jsonc) ve [bildirim hizmetini](config/dunstrc) oturum başına bir kez başlat. Şeritte açık uygulama listesi bulunmaz.
4. İki [kısayolu](shortcuts) XDG masaüstü dizinine kopyalayabilirsin. Çalıştırma izni vermeden önce içeriklerini incele. İkisi de Dolphin’i açar.

```sh
desk=$(xdg-user-dir DESKTOP)
if [ -n "$desk" ] && [ "$desk" != "$HOME" ]; then
    mkdir -p "$desk"
    for f in shortcuts/*.desktop; do
        target="$desk/$(basename "$f")"
        if [ ! -e "$target" ] && [ ! -L "$target" ]; then install -m 700 "$f" "$target"; fi
    done
fi
```

Geri dönmek için eski oturumu seç, önceki Lua ayarlarını yükle ve yalnızca kurduğun kısayolları ve masaüstü programını kaldır. Masaüstü dizinindeki kişisel dosyalarını koru.

## Doğrulama ve lisans

[Elle deneme adımları](tests/README.md) odak, döşeme, küçültme, geri yükleme, şeffaf katmanlar ve dil değişimini kapsar. Yamaya Hyprtester testleri de dahildir. Betterland bağımsız bir uyarlamadır. Hyprland lisansı [licenses/Hyprland.txt](licenses/Hyprland.txt) içindedir. Wayland protokol dosyaları kendi lisans bildirimlerini içerir.
