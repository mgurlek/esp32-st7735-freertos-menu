# ESP32-S3 + ST7735: iki sayfalık menü örneği

[English](README.md)

ESP32-S3 ile 128x128 ST7735 SPI ekranı süren küçük bir ESP-IDF örneği. Buton iki metin sayfası arasında geçiş yapar, anahtar (switch) karanlık veya aydınlık modu seçer.

Harici ekran kütüphanesi kullanılmaz: SPI kurulumu, ekran başlatma, 5x7 ASCII font ve yazı çizimi [`main/main.c`](main/main.c) dosyasındadır. Her şey, girişleri sürekli okuyan tek bir FreeRTOS görevinde (`app_main`) çalışır. Tam bir menü altyapısı değil, okuyup değiştirebileceğiniz bir başlangıç noktasıdır.

## Nasıl çalışır?

Açılışta `app_main()` sırasıyla:

1. DC ve RST pinlerini çıkış yapar.
2. SPI hattını başlatır (SPI2, 20 MHz, mod 0) ve ekranı aygıt olarak ekler.
3. Ekranı resetleyip başlatır.
4. Buton ve switch pinlerini pull-up'lı giriş yapar.

Ardından yaklaşık 20 ms'de bir dönen bir döngüye girer. Switch konumu değişince renkler güncellenir ve açık sayfa yeniden çizilir. Butona basıldığı algılanınca (50 ms debounce ile) sonraki sayfaya geçilir. Ekran yalnızca bu olaylarda ve açılışta bir kez yeniden çizilir.

| Fonksiyon | Görevi |
|---|---|
| `lcd_cmd()`, `lcd_data()` | SPI üzerinden komut veya veri gönderir |
| `lcd_spi_pre_transfer_callback()` | Her aktarımdan önce DC pinini ayarlar: komutta düşük, veride yüksek |
| `lcd_init()` | Donanım ve yazılım reseti, uykudan çıkış, 16 bit renk, yön, ekranı açma |
| `lcd_set_window()` | Yazılacak dikdörtgeni seçer, ekran kaydırma değerlerini ekler |
| `lcd_fill_screen()` | Ekranı tek bir RGB565 rengiyle doldurur |
| `draw_char()` | 5x7 fonttaki bir karakteri piksele çevirip gönderir |
| `draw_text()` | Metni satır atlama ve otomatik kaydırma ile yazar |
| `draw_page()` | Ekranı temizleyip seçili sayfayı çizer |

Örnek sayfalarda ASCII harflerle yazılmış kısa Türkçe metinler gösterilir.

## Donanım

- ESP32-S3 geliştirme kartı
- ST7735 SPI TFT ekran modülü, 128x128
- Basmalı buton
- Aç/kapa anahtarı (switch)
- Bağlantı kabloları

## Bağlantılar

| Parça | Modül pini | ESP32-S3 |
|---|---|---|
| Ekran | SCK / SCL | GPIO12 |
| Ekran | MOSI / SDA | GPIO11 |
| Ekran | CS | GPIO10 |
| Ekran | DC / A0 | GPIO8 |
| Ekran | RST / RES | GPIO9 |
| Ekran | VCC, LED / BL | Modülünüzün veri sayfasına bakın (genelde 3V3) |
| Ekran | GND | GND |
| Buton | bir ucu | GPIO1 |
| Buton | diğer ucu | GND |
| Switch | ortak uç | GPIO2 |
| Switch | yan uçlardan biri | GND |

Buton ve switch dahili pull-up dirençlerini kullanır, harici direnç gerekmez. Switch kapalıyken (GPIO2 düşük) karanlık mod, açıkken aydınlık mod seçilir.

Pinler `main/main.c` dosyasının başında tanımlıdır.

## Derleme ve yükleme

[ESP-IDF v5.5.2](https://docs.espressif.com/projects/esp-idf/en/v5.5.2/esp32s3/get-started/index.html) gerekir.

```sh
git clone https://github.com/mgurlek/esp32-st7735-freertos-menu.git
cd esp32-st7735-freertos-menu
idf.py set-target esp32s3
idf.py build
idf.py -p PORT flash monitor
```

`PORT` yerine kendi seri portunuzu yazın, örneğin `COM5`, `/dev/ttyUSB0` veya `/dev/cu.usbmodem101`. Monitörden `Ctrl+]` ile çıkılır.

### Dev container

Depoda `espressif/idf` imajını temel alan bir dev container bulunur. Docker ve Dev Containers eklentisi kurulu VS Code'da **Reopen in Container** seçeneğini kullanıp yukarıdaki derleme komutlarını çalıştırın. Konteynerden USB erişimi işletim sisteminize bağlıdır; kart görünmüyorsa yüklemeyi ana sistemden yapın.

## Sayfa ekleme

1. `main/main.c` içindeki `draw_page()` fonksiyonuna yeni bir dal ekleyin:

   ```c
   } else if (page == 2) {
       draw_text(spi, 2, 10, "Sayfa 2:\nMerhaba!", text_color, bg_color);
   }
   ```

2. `app_main()` içindeki `page = (page + 1) % 2;` satırında `2` olan sayfa sayısını `3` yapın.

Bir satıra yaklaşık 21 karakter sığar. Uzun metin otomatik alt satıra geçer, `\n` yeni satır başlatır. Ekranın altına taşan metin kaydırılmaz.

## Sorun giderme

| Belirti | Çözüm |
|---|---|
| Görüntü kaymış veya kenarlarda parazit çizgileri var | `OFFSET_X` ve `OFFSET_Y` değerlerini değiştirin. Ekrandan ekrana değişir; `2,3`, `2,1` ve `0,0` yaygındır. |
| Kırmızı ve mavi yer değiştirmiş | `lcd_init()` içindeki `MADCTL` değerini `0xC0` yerine `0xC8` yapın. |
| Görüntü dönük veya aynalı | `MADCTL` (`0x36`) yön bitlerini değiştirin. |
| Ekran beyaz veya boş kalıyor | Bağlantıları, beslemeyi ve arka ışık pinini kontrol edin. |

## Sınırlamalar

- Yalnızca yazdırılabilir ASCII karakterler desteklenir; Türkçe karakterler doğru çizilmez.
- Ekran başlatma dizisi asgaridir (gamma ve kare hızı ayarı yoktur).
- Girişler döngüde okunur; kesme veya kuyruk kullanılmaz.

## Lisans

[MIT](LICENSE)
