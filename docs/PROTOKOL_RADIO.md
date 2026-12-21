# Protokol Radio idLap v1

idLap v1 mengirim event lintasan sebagai ESP-NOW broadcast pada kanal yang
disetel sama di transponder dan decoder. Tidak ada enkripsi atau data rahasia.
CRC16-CCITT digunakan untuk mendeteksi paket rusak, bukan autentikasi.

## Payload aplikasi (16 byte)

| Offset | Ukuran | Isi |
| --- | --- | --- |
| 0 | 2 | ASCII `IL` |
| 2 | 1 | versi `1` |
| 3 | 1 | tipe event lintasan `1`, salinan berjeda `2`, atau ACK `3` |
| 4 | 4 | ID transponder little-endian, `1..999999` |
| 8 | 2 | nonce boot little-endian |
| 10 | 2 | nomor urut little-endian |
| 12 | 2 | tipe 1/3: nol; tipe 2: waktu tunda pengiriman dalam satuan 10 us, 1..65000 |
| 14 | 2 | CRC16-CCITT untuk byte `0..13`, little-endian |

Decoder hanya boleh mengeluarkan lap setelah seluruh field dan CRC valid.
Duplikat burst ditentukan dari kombinasi ID, nonce boot, dan nomor urut.

## Salinan berjeda

Firmware transponder mengirim tiga paket tipe 1 segera setelah event IR, lalu
salinan tipe 2 pada 15, 45, 100, 180, 300, 450 dan 600 ms bila ACK belum diterima, ditambah jitter 0?8 ms per transponder/event. Semua paket membawa ID, nonce
dan nomor urut event yang sama. Decoder lama tetap menerima tiga paket awal.
Decoder baru mengurangi waktu tunda yang dilaporkan tipe 2 dari timestamp
penerimaan sebelum membentuk frame ZRound; latensi radio aktual tetap dapat
menambah variasi. Salinan yang diterima setelah salinan awal ditolak oleh
deduplikasi. Pengiriman yang ditolak langsung oleh API tetap menyelesaikan satu
percobaan sehingga pengirim tidak terkunci menunggu callback yang tidak datang.

Decoder mengirim ACK tipe 3 untuk event yang sudah diterima, termasuk salinan
ulang apabila ACK sebelumnya tidak sampai. Transponder tetap mengirim tiga
paket legacy pertama, tetapi berhenti mengirim salinan berjeda setelah ACK
dengan ID, nonce dan nomor urut yang sama diterima. Decoder tidak menghitung
ACK sebagai lap.

ACK dijadwalkan per ID/nonce/urutan, setelah antrean penerimaan kosong dan
tidak ada paket masuk selama 4 ms. Jeda minimal antar-ACK adalah 3 ms agar
penerimaan paket mobil lain tetap memperoleh kesempatan.
