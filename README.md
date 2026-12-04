# Alat Latihan Kode Morse — ESP32 + Buzzer + Tombol + LCD I2C

Titik dan garis ini sebenarnya huruf, kau bisa membacanya. Alat kecil ini
mengubah ketukan jarimu jadi huruf di LCD 16x2 — tekan sebentar jadi titik,
tahan lebih lama jadi garis, buzzer membunyikan tiap ketukan dengan nada
880 Hz. Tanpa alat ini, menghafal kode Morse dari tabel membosankan dan
cepat lupa; dengan alat ini, jarimu belajar lewat bunyi dan huruf yang
langsung tampil.

Video penjelasan (60 detik):
https://www.youtube.com/shorts/y3tFKr1eeSE

## Komponen

| Bagian | Keterangan |
|---|---|
| ESP32 DevKit | Otak alat, membaca tombol dan men-decode kode Morse |
| LCD 16x2 I2C (0x27) | Tampil huruf hasil decode + teks yang terbentuk |
| Tombol push button | Tombol kunci, aktif LOW (INPUT_PULLUP) |
| Buzzer pasif | Bunyi tiap ketukan, nada 880 Hz |
| Adaptor USB 5V 2A | Catu daya |

## Wiring

| Dari | Ke |
|---|---|
| Tombol kunci (satu kaki) | ESP32 GPIO15 |
| Tombol kunci (kaki lain) | GND |
| Buzzer pasif (+) | ESP32 GPIO25 |
| Buzzer pasif (-) | GND |
| LCD SDA | ESP32 GPIO21 |
| LCD SCL | ESP32 GPIO22 |
| LCD VCC | 5V |
| LCD GND | GND |
| Adaptor USB 5V | ESP32 VIN |
| Semua GND | Digabung |

Skema lengkap: [schematic.png](schematic.png)

## Cara kerja

Kode Morse standar ITU hanya punya dua bunyi: titik dan garis. Satu unit
waktu adalah 120 ms (sekitar 10 WPM, cocok untuk pemula):

```
titik          = 1 unit  = 120 ms
garis          = 3 unit  = 360 ms
jeda antar elemen = 1 unit = 120 ms
jeda antar huruf  = 3 unit = 360 ms
jeda antar kata   = 7 unit = 840 ms
```

ESP32 mengukur lama tombol ditekan: kurang dari 300 ms berarti titik,
300 ms atau lebih berarti garis. Setelah 360 ms tanpa ketukan, rangkaian
titik-garis yang terkumpul di-decode menjadi satu huruf lewat tabel Morse
lengkap A-Z dan 0-9. Setelah 840 ms tanpa ketukan, sebuah spasi ditambah
ke teks (jeda kata).

Contoh kode (standar internasional): A = titik-garis (.-), S = tiga titik
(...), E = satu titik (.), O = tiga garis (---). Jadi SOS adalah tiga
titik, tiga garis, tiga titik (... --- ...).

## Dua mode

| Mode | Cara kerja |
|---|---|
| LATIH | Ketuk kode bebas; LCD menampilkan huruf hasil decode dan teks yang terbentuk (huruf demi huruf, spasi antar kata) |
| UJI | ESP32 menampilkan satu huruf target acak di LCD; pengguna mengetuk kodenya; LCD menilai BENAR atau SALAH plus skor; huruf target berikutnya tampil setelah 1 detik |

Ganti mode: tahan tombol lebih dari 3 detik saat idle, lalu lepas tombol.
Garis paling lama sekitar 1 detik, jadi tahan 3 detik tidak mungkin
tertukar dengan garis. Skor mode uji dihitung ulang setiap masuk mode UJI.

## Batas dan catatan

| Hal | Nilai |
|---|---|
| Unit waktu | 120 ms (sekitar 10 WPM) |
| Ambang titik/garis | 300 ms (di bawah = titik, selebihnya = garis) |
| Jeda huruf | 360 ms |
| Jeda kata | 840 ms |
| Ganti mode | Tahan tombol lebih dari 3 detik saat idle |
| Nada buzzer | 880 Hz (nada A5) |
| Debounce tombol | 20 ms |
| Tabel Morse | A-Z dan 0-9 lengkap (standar ITU) |
| Pin tombol | GPIO15 (INPUT_PULLUP, aktif LOW) |
| Pin buzzer | GPIO25 |
| Pin LCD | SDA GPIO21, SCL GPIO22, alamat 0x27 |

Perhatian: tombol memakai INPUT_PULLUP internal ESP32, jadi tidak perlu
resistor pull-up luar — satu kaki tombol ke GPIO15, kaki lain langsung ke
GND. Buzzer yang dipakai adalah buzzer pasif (butuh sinyal tone dari
ESP32); buzzer aktif yang bunyi sendiri dengan tegangan DC tidak cocok
di sini karena nadanya tidak bisa diatur lewat tone().

## Konfigurasi di sketch

| Konstanta | Nilai bawaan | Arti |
|---|---|---|
| `PIN_TOMBOL` | 15 | Tombol kunci, aktif LOW |
| `PIN_BUZZER` | 25 | Buzzer pasif |
| `PIN_SDA_LCD` | 21 | SDA bus I2C |
| `PIN_SCL_LCD` | 22 | SCL bus I2C |
| `ALAMAT_LCD` | 0x27 | Alamat I2C LCD 16x2 |
| `UNIT_MS` | 120 | 1 unit waktu (ms) |
| `AMBANG_GARIS_MS` | 300 | Ambang titik/garis (ms) |
| `JEDA_HURUF_MS` | 360 | Jeda antar huruf (ms) |
| `JEDA_KATA_MS` | 840 | Jeda antar kata (ms) |
| `TAHAN_GANTI_MODE_MS` | 3000 | Tahan tombol untuk ganti mode (ms) |
| `FREKUENSI_BUZZER_HZ` | 880 | Nada buzzer (Hz) |
| `BAUD_SERIAL` | 115200 | Kecepatan Serial Monitor |

## Compile (terverifikasi)

- Board: ESP32 DevKit (esp32:esp32:esp32), ESP32 core 4.0.0, arduino-cli 1.6.0
- Sketch: 335.850 byte (25%) dari 1.310.720 byte flash
- RAM: 25.080 byte (7%) dari 327.680 byte
- Library: LiquidCrystal_I2C 1.1.2 (lihat folder `libraries/`)
