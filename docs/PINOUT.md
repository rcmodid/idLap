# Pinout standar idLap — ESP32-C3 SuperMini

Semua sinyal I/O memakai logika 3,3 V. Jangan menghubungkan output penerima IR
5 V langsung ke ESP32-C3.

## Transponder

| Fungsi | GPIO | Perilaku |
| --- | ---: | --- |
| OUT penerima IR 38 kHz | 1 | Input interrupt dengan `INPUT_PULLUP`, diaktifkan setelah pin suplai receiver siap. Sinyal OUT harus logika 3,3 V. |
| GND penerima IR | 2 | Output tetap `LOW` (sekitar 0 V) setelah firmware berjalan. Bukan GND permanen saat reset. |
| VCC penerima IR | 3 | Output tetap `HIGH` (nominal 3,3 V) setelah firmware berjalan. Khusus receiver IR berarus kecil, bukan LED IR atau beban tambahan. |
| LED status onboard | 8 | Aktif LOW. Mati saat idle; menyala 500 ms saat frame IR valid terdeteksi dan durasinya diperbarui ketika hasil pengiriman ESP-NOW diterima. |
| USB native | 18/19 | Flash dan konfigurasi serial USB. |

Urutan sambungan receiver: **OUT → GPIO1, GND → GPIO2, VCC → GPIO3**.
Periksa urutan kaki pada datasheet receiver; jangan mengandalkan bentuk kemasan.
GPIO3 tidak lagi tersedia untuk buzzer transponder. GPIO powering tidak mengubah
pinout decoder.

Firmware mengatur latch GPIO2 ke LOW sebelum mengaktifkan output, lalu latch
GPIO3 ke HIGH sebelum output, dan terakhir mengaktifkan pull-up GPIO1. GPIO2
merupakan strapping pin saat boot; jangan tambahkan pull-down atau mengikatnya
permanen ke GND. Pin suplai tidak dijamin aktif selama reset/bootloader.
Gunakan receiver 3,3 V berarus kecil, misalnya TSOP38238 (arus tipikal 0,35 mA
pada kondisi datasheet), dan validasi tegangan serta boot pada hardware nyata.
GPIO bukan regulator daya; HIGH/LOW nominal bukan jaminan tegangan tepat
3,300 V/0,000 V di bawah semua beban. Firmware lama tidak otomatis mendukung
wiring GPIO powering ini.

Referensi: [Espressif GPIO/strapping](https://docs.espressif.com/projects/esp-hardware-design-guidelines/en/latest/esp32c3/schematic-checklist.html),
[Vishay TSOP382/384](https://www.vishay.com/docs/82491/tsop382.pdf).

Firmware transponder menggunakan `WiFi.mode(WIFI_STA)` dan ESP-NOW broadcast.
Ia tidak membuat access point Wi-Fi, tidak menerima kredensial Wi-Fi, dan tidak
menjalankan pemindaian Wi-Fi.

## Decoder minimal

| Fungsi | GPIO | Catatan |
| --- | ---: | --- |
| Pemancar IR 38 kHz | 0 | RMT mengirim frame gate setiap 20 ms. Gunakan driver LED IR. |
| LED biru onboard | 8 | Aktif LOW, menyala 500 ms saat transponder valid terdeteksi. |
| LED deteksi / LED gate | 1 | Output aktif HIGH selama 500 ms setelah deteksi valid. Gunakan resistor/driver sesuai beban. |
| Buzzer aktif opsional | 3 | Output aktif HIGH selama 80 ms setelah deteksi valid, di semua varian. Gunakan transistor bila buzzer melebihi kemampuan GPIO. |
| USB native | 18/19 | ZRound USB dan flash. |

LED biru onboard, LED gate, dan buzzer didukung oleh semua varian decoder.
Hanya paket radio valid yang bukan duplikat burst yang memicu indikator.

## Decoder OLED: indikator WS2812 opsional

Profil `c3_decoder_oled` memakai **GPIO10** untuk satu WS2812/WS2812B RGB. Profil `c3_decoder_lengkap` memakai **GPIO2** karena GPIO10 digunakan untuk reset W5500. GPIO2 adalah pin strapping, sehingga masukan level shifter harus berimpedansi tinggi selama boot dan tidak menarik pin ke LOW.

| WS2812 | Sambungan |
| --- | --- |
| DIN | GPIO10 (OLED) atau GPIO2 (W5500) melalui level shifter 3,3 V ke 5 V (misalnya 74AHCT125), lalu resistor seri 330 ohm |
| VDD / 5V | Suplai 5 V, bukan pin GPIO atau pin 3V3 |
| GND | GND bersama ESP32-C3 dan suplai 5 V |
| DOUT | Tidak disambungkan |

Pasang kapasitor bypass 100 nF dekat LED. Sediakan anggaran hingga 60 mA untuk
satu LED putih penuh, di luar kebutuhan board dan OLED. Pinout OLED tetap
SDA GPIO20 dan SCL GPIO21. GPIO10 tetap khusus WS2812 pada varian OLED tanpa W5500.

- Merah redup (RGB 16,0,0) berkedip (500 ms nyala / 500 ms mati): aplikasi timing belum terhubung, termasuk
  saat USB tersambung ke PC tetapi aplikasi belum dibuka/connect, atau daya dari adaptor/kabel tanpa data.
- Putih redup (RGB 3,3,3, sekitar 1,2% nilai kanal): aplikasi timing terhubung lewat USB.
- Biru redup (RGB 0,0,3): aplikasi timing terhubung lewat BLE.
- Kuning redup (RGB 3,3,0): aplikasi timing terhubung lewat WebSocket atau TCP.
- Hijau penuh: transponder valid, bukan duplikat burst, terbaca; berlangsung 200 ms.
  Deteksi berikutnya mengulang durasi dari event terbaru, sehingga event rapat
  dapat tampak hijau terus sampai 200 ms setelah event terakhir.

Hanya hijau deteksi memakai kanal 255; merah memakai kanal 16 dan putih USB memakai kanal 3.
Hijau menggantikan seluruh warna koneksi selama pulsa, lalu kembali ke status koneksi terbaru. Pergantian koneksi saat
pulsa tidak memotong atau mencampur hijau. Driver warna memakai timing pulsa WS2812 Arduino
dengan pengiriman RMT asinkron. Pada profil ini, IR diinisialisasi lebih dahulu
memakai `rmtInit` bawaan Arduino (kanal TX 0), lalu RGB memakai allocator yang sama
dan mendapatkan kanal TX 1. Tidak ada
pergantian mode/pin RMT atau SPI untuk LED. IR mengirim frame secara asinkron;
LED mengirim hanya satu frame 24 bit saat warna berubah (sekitar 30 us).
Durasi deteksi 200 ms memakai timer, bukan delay. Gate `micros()` menjaga reset
minimal 300 us antarpengiriman. Profil tanpa WS2812 tetap memakai driver IR
sebelumnya.

Status "terhubung" mengikuti aplikasi timing, bukan sekadar bus USB. Putih menyala
setelah decoder menerima perintah ZRound valid (`%C&` atau `%I&`) lewat USB.
Koneksi kembali merah bila bus USB hilang (`HWCDC::isPlugged()`) selama 1 detik
atau tidak ada aktivitas pengiriman payload USB selama 3 detik. Decoder mengirim
`%T` tiap 500 ms dan mencatat progres lewat event TX HWCDC. Jika sesi USB dilepas karena kehilangan bus atau TX macet, handshake baru diperlukan. Mode BLE atau jaringan baru dapat mengambil sesi setelah pelepasan. Karena USB CDC native tidak
menyediakan status aplikasi COM secara langsung, penutupan port terdeteksi jika
host berhenti mengambil data.
Host yang suspend dapat terbaca terlepas.
Jika satu-satunya daya berasal dari USB, mencabut USB mematikan board dan LED;
merah setelah pencabutan hanya terlihat bila board tetap mendapat daya eksternal
yang sesuai. Hindari backfeed antara suplai eksternal dan USB.

Validasi warna, level shifter, cabut/pasang USB dengan daya eksternal, dan
keterbacaan di bawah matahari pada hardware sebelum digunakan di lintasan.
Brightness penuh tidak menjamin LED terlihat jelas di semua kondisi outdoor.

## Decoder USB + OLED + W5500

| Fungsi | GPIO |
| --- | ---: |
| W5500 SCK | 4 |
| W5500 MISO | 5 |
| W5500 MOSI | 6 |
| W5500 CS | 7 |
| W5500 RESET | 10 |
| OLED I²C SDA | 20 |
| OLED I²C SCL | 21 |

GPIO9 tetap dicadangkan untuk boot. GPIO2 dipakai sebagai data WS2812 hanya pada profil W5500; pertahankan kondisi strapping yang benar saat reset.
Pada transponder, GPIO2 dipakai sebagai GND receiver setelah boot. GPIO12–17
dicadangkan flash, sedangkan GPIO18–19 dicadangkan USB native.
