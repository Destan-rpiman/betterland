# Verification · Doğrulama

Use a separate test session, an empty desktop folder and disposable files. Run `./tests/check.sh` after `./build.sh prepare`. With a pristine upstream tree, use `./tests/check.sh /path/to/Hyprland` instead. The script checks sources only.

Ayrı bir deneme oturumu, boş bir masaüstü klasörü ve geçici dosyalar kullan. `./build.sh prepare` ardından `./tests/check.sh` çalıştır. Elinde değiştirilmemiş kaynak varsa `./tests/check.sh /path/to/Hyprland` komutunu kullan. Betik yalnızca kaynakları denetler.

| English | Türkçe |
| --- | --- |
| Click empty desktop space, open a terminal and type without moving the mouse. Open a second one and type again. The last window receives input. | Boş masaüstüne tıkla, terminal aç ve fareyi oynatmadan yaz. İkincisini açıp tekrar yaz. Girdi son pencereye gider. |
| Check that both windows tile and have borders. Super+C closes only the focused terminal. | İki pencere de döşeli ve kenarlıklı olmalı. Win+C sadece odaktaki terminali kapatmalı. |
| In a window with its own controls, press the square twice. The second press restores the tiled layout. Press minimize. The window disappears and the remaining tile expands. | Kendi düğmeleri olan bir pencerede kareye iki kez bas. İkinci basışta döşeli düzene dönmeli. Küçültünce pencere kaybolmalı ve komşusu genişlemeli. |
| Open Super+Tab. Search, select the minimized card and press Enter. Confirm the former workspace and keyboard focus. | Win+Tab ile ara, küçültülmüş kartı seçip Enter’a bas. Eski çalışma alanını ve klavye odağını doğrula. |
| Test a floating window tagged `+masa-transparent` over another app. Super+V should change the underlying app. With nothing beneath it, the overlay stays untouched. | Bir uygulamanın üzerine `+masa-transparent` etiketli yüzen pencere aç. Win+V arkadaki uygulamayı değiştirmeli. Altı boşken katman değişmemeli. |
| Drag a rounded selection around two temporary items, move them and switch languages. Add an installed app. Move a test file to Trash and restore it in Dolphin. | Yuvarlatılmış seçimle iki geçici öğeyi seç, taşı ve dili değiştir. Yüklü bir programı ekle. Deneme dosyasını çöpe taşı ve Dolphin’de geri yükle. |
| With Dunst enabled, issue `notify-send Betterland`. Check entry from the top, upward exit and the absence of a task list. | Dunst çalışırken `notify-send Betterland` komutunu ver. Bildirim üstten inmeli, yukarı çıkmalı ve görev listesi görünmemeli. |

The patch includes `masaMinimizeAndRestore`, `masaTransparentDoesNotFloatOrCloseAlone` and `masaTranslucentTerminalAcceptsFocusAndClose` for Hyprtester. Use its isolated test session only. Its cleanup closes test windows.

Yama üç Hyprtester testi içerir. Temizlik adımı test pencerelerini kapattığı için yalnızca yalıtılmış test oturumunda çalıştır.
