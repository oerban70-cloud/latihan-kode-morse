// Alat Latihan Kode Morse — ESP32 + buzzer + tombol + LCD I2C 16x2
//
// Belajar kode Morse dengan mengetuk tombol kunci: tekan sebentar jadi
// titik, tahan lebih lama jadi garis. Buzzer membunyikan tiap ketukan
// (nada 880 Hz) dan LCD menampilkan huruf hasil decode.
//
// Kode Morse standar ITU yang dipakai:
//   titik = 1 unit, garis = 3 unit, jeda antar elemen 1 unit,
//   jeda antar huruf 3 unit, jeda antar kata 7 unit.
//   Unit 120 ms (sekitar 10 WPM, cocok untuk pemula).
//   Ambang titik/garis: tekan kurang dari 300 ms = titik,
//   300 ms atau lebih = garis.
//   Jeda huruf 360 ms, jeda kata 840 ms.
//
// Dua mode:
//   LATIH — ketuk kode bebas, LCD menampilkan huruf hasil decode dan
//           teks yang terbentuk (huruf demi huruf, spasi antar kata).
//   UJI   — ESP32 menampilkan satu huruf target acak di LCD, pengguna
//           mengetuk kodenya, LCD menilai BENAR atau SALAH plus skor.
//           Huruf target berikutnya tampil setelah 1 detik.
// Ganti mode: tahan tombol lebih dari 3 detik saat idle, lalu lepas
// tombol. Garis paling lama sekitar 1 detik, jadi tahan 3 detik tidak
// mungkin tertukar dengan garis.
//
// Contoh kode (standar internasional):
//   A = .-      S = ...     E = .       O = ---
//   (tabel lengkap A-Z dan 0-9 ada di bawah)
//
// Wiring:
//   Tombol kunci (push button, aktif LOW, INPUT_PULLUP) -> GPIO15
//     (satu kaki tombol ke GPIO15, kaki lain ke GND)
//   Buzzer pasif -> GPIO25 (tone 880 Hz)
//   LCD SDA -> GPIO21
//   LCD SCL -> GPIO22
//   LCD VCC -> 5V, LCD GND -> GND
//   Catu    -> USB 5V ke VIN ESP32
//
// Board: ESP32 DevKit (esp32:esp32:esp32), ESP32 core 4.0.0.
// Library: LiquidCrystal_I2C 1.1.2 (lihat folder libraries/).

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------- konfigurasi pin & konstanta ----------
const uint8_t PIN_TOMBOL        = 15;    // tombol kunci, aktif LOW (INPUT_PULLUP)
const uint8_t PIN_BUZZER        = 25;    // buzzer pasif
const uint8_t PIN_SDA_LCD       = 21;    // SDA bus I2C
const uint8_t PIN_SCL_LCD       = 22;    // SCL bus I2C
const uint8_t ALAMAT_LCD        = 0x27;  // alamat I2C LCD 16x2
const uint8_t KOLOM_LCD         = 16;    // lebar LCD
const uint8_t BARIS_LCD         = 2;     // jumlah baris LCD
const uint32_t BAUD_SERIAL      = 115200;  // kecepatan Serial Monitor

// Pewaktuan kode Morse (milidetik). Satu unit = 120 ms (sekitar 10 WPM).
const uint16_t UNIT_MS          = 120;   // 1 unit: titik dan jeda antar elemen
const uint16_t AMBANG_GARIS_MS  = 300;   // tekan di bawah ini = titik, selebihnya = garis
const uint16_t JEDA_HURUF_MS    = 360;   // 3 unit: jeda antar huruf
const uint16_t JEDA_KATA_MS     = 840;   // 7 unit: jeda antar kata
const uint16_t TAHAN_GANTI_MODE_MS = 3000;  // tahan tombol selama ini = ganti mode
const uint16_t JEDA_TARGET_BARU_MS = 1000;  // jeda sebelum huruf target uji berikutnya
const uint16_t DEBOUNCE_MS      = 20;    // debounce tombol

// Nada buzzer (Hz) dan durasi bunyi penilaian mode uji.
const uint16_t FREKUENSI_BUZZER_HZ = 880;  // nada A5
const uint16_t BUNYI_BENAR_MS   = 150;   // bunyi jawaban benar
const uint16_t BUNYI_SALAH_MS   = 400;   // bunyi jawaban salah (lebih panjang)

LiquidCrystal_I2C lcd(ALAMAT_LCD, KOLOM_LCD, BARIS_LCD);

// ---------- tabel kode Morse A-Z dan 0-9 ----------
// Titik = '.', garis = '-'. Standar ITU.
struct EntriMorse {
  char huruf;
  const char *kode;
};

const EntriMorse TABEL_MORSE[] = {
  {'A', ".-"},   {'B', "-..."}, {'C', "-.-."}, {'D', "-.."},
  {'E', "."},    {'F', "..-."}, {'G', "--."},  {'H', "...."},
  {'I', ".."},   {'J', ".---"}, {'K', "-.-"},  {'L', ".-.."},
  {'M', "--"},   {'N', "-."},   {'O', "---"},  {'P', ".--."},
  {'Q', "--.-"}, {'R', ".-."},  {'S', "..."},  {'T', "-"},
  {'U', "..-"},  {'V', "...-"}, {'W', ".--"},  {'X', "-..-"},
  {'Y', "-.--"}, {'Z', "--.."},
  {'1', ".----"}, {'2', "..---"}, {'3', "...--"}, {'4', "....-"},
  {'5', "....."}, {'6', "-...."}, {'7', "--..."}, {'8', "---.."},
  {'9', "----."}, {'0', "-----"},
};
const uint8_t JUMLAH_ENTRI_MORSE = sizeof(TABEL_MORSE) / sizeof(TABEL_MORSE[0]);

// ---------- state ----------
enum ModeLatihan : uint8_t { MODE_LATIH = 0, MODE_UJI = 1 };
ModeLatihan modeSaatIni = MODE_LATIH;

bool tombolDitekan = false;          // status tombol sekarang (setelah debounce)
bool tombolDitekanSebelumnya = false;
unsigned long waktuTekanMulai = 0;   // saat tombol mulai ditekan
unsigned long waktuLepasTerakhir = 0;  // saat tombol terakhir dilepas
unsigned long waktuDebounceTerakhir = 0;
bool sedangMenungguPenilaian = false;  // mode uji: sudah dinilai, tunggu target baru

String kodeBerjalan = "";   // elemen titik/garis huruf yang sedang diketuk
String teksTerbentuk = "";  // teks hasil decode (mode latih)
char hurufTarget = 'A';     // huruf target acak (mode uji)
uint16_t skorBenar = 0;     // jawaban benar (mode uji)
uint16_t skorTotal = 0;     // jumlah soal yang dijawab (mode uji)
unsigned long waktuPenilaianTerakhir = 0;

// ---------- cari kode Morse dari huruf ----------
const char *kodeDariHuruf(char huruf) {
  for (uint8_t i = 0; i < JUMLAH_ENTRI_MORSE; i++) {
    if (TABEL_MORSE[i].huruf == huruf) {
      return TABEL_MORSE[i].kode;
    }
  }
  return "";
}

// ---------- decode rangkaian titik/garis menjadi huruf ----------
// Mengembalikan hurufnya, atau '?' bila kodenya tidak dikenal.
char decodeKode(const String &kode) {
  for (uint8_t i = 0; i < JUMLAH_ENTRI_MORSE; i++) {
    if (kode == TABEL_MORSE[i].kode) {
      return TABEL_MORSE[i].huruf;
    }
  }
  return '?';
}

// ---------- bunyi buzzer ----------
void bunyiMulai() {
  tone(PIN_BUZZER, FREKUENSI_BUZZER_HZ);
}

void bunyiBerhenti() {
  noTone(PIN_BUZZER);
}

// Bunyi singkat untuk penilaian mode uji (benar = pendek, salah = panjang).
void bunyiPenilaian(bool benar) {
  tone(PIN_BUZZER, FREKUENSI_BUZZER_HZ);
  delay(benar ? BUNYI_BENAR_MS : BUNYI_SALAH_MS);
  noTone(PIN_BUZZER);
}

// ---------- tampil LCD ----------
// Baris 1 dan 2 selalu diisi penuh 16 karakter supaya sisa huruf lama
// tidak tertinggal di layar.
void tampilLcd(const String &baris1, const String &baris2) {
  lcd.setCursor(0, 0);
  lcd.print(baris1);
  for (int i = baris1.length(); i < KOLOM_LCD; i++) {
    lcd.print(' ');
  }
  lcd.setCursor(0, 1);
  lcd.print(baris2);
  for (int i = baris2.length(); i < KOLOM_LCD; i++) {
    lcd.print(' ');
  }
}

// Tampilan mode latih: baris 1 teks yang terbentuk, baris 2 kode berjalan.
void tampilLatih() {
  String baris1 = teksTerbentuk.length() > 0
                  ? teksTerbentuk.substring(max(0, (int)teksTerbentuk.length() - KOLOM_LCD))
                  : "LATIH: ketuk";
  tampilLcd(baris1, "Kode: " + kodeBerjalan);
}

// Tampilan mode uji: baris 1 huruf target, baris 2 kode berjalan + skor.
void tampilUji() {
  String baris1 = "Ketuk: ";
  baris1 += hurufTarget;
  baris1 += " (";
  baris1 += kodeDariHuruf(hurufTarget);
  baris1 += ")";
  String baris2 = "Kode: " + kodeBerjalan;
  tampilLcd(baris1, baris2);
}

// Tampilan skor mode uji setelah satu huruf dinilai.
void tampilHasilUji(bool benar) {
  String baris1 = benar ? "BENAR!" : "SALAH!";
  baris1 += " target ";
  baris1 += hurufTarget;
  String baris2 = "Skor: ";
  baris2 += skorBenar;
  baris2 += "/";
  baris2 += skorTotal;
  tampilLcd(baris1, baris2);
}

// ---------- pilih huruf target acak baru (mode uji) ----------
void targetBaru() {
  hurufTarget = 'A' + random(26);
  kodeBerjalan = "";
  sedangMenungguPenilaian = false;
  tampilUji();
  Serial.print("Target baru: ");
  Serial.println(hurufTarget);
}

// ---------- ganti mode (tahan tombol lebih dari 3 detik, lalu lepas) ----------
void gantiMode() {
  modeSaatIni = (modeSaatIni == MODE_LATIH) ? MODE_UJI : MODE_LATIH;
  kodeBerjalan = "";
  teksTerbentuk = "";
  sedangMenungguPenilaian = false;
  if (modeSaatIni == MODE_UJI) {
    skorBenar = 0;
    skorTotal = 0;
    targetBaru();
    Serial.println("Mode: UJI");
  } else {
    tampilLatih();
    Serial.println("Mode: LATIH");
  }
  tampilLcd(modeSaatIni == MODE_LATIH ? "Mode: LATIH" : "Mode: UJI",
            modeSaatIni == MODE_LATIH ? "Ketuk kode bebas" : "Ketuk huruf target");
  delay(1200);
  if (modeSaatIni == MODE_LATIH) {
    tampilLatih();
  } else {
    tampilUji();
  }
}

// ---------- nilai satu huruf di mode uji ----------
// Dipanggil saat jeda huruf (360 ms tanpa ketukan) setelah kode terkumpul.
void nilaiJawabanUji() {
  char hasil = decodeKode(kodeBerjalan);
  bool benar = (hasil == hurufTarget);
  skorTotal++;
  if (benar) {
    skorBenar++;
  }
  Serial.print("Jawaban: ");
  Serial.print(kodeBerjalan);
  Serial.print(" -> ");
  Serial.print(hasil);
  Serial.print(benar ? " BENAR" : " SALAH");
  Serial.print(" (skor ");
  Serial.print(skorBenar);
  Serial.print("/");
  Serial.print(skorTotal);
  Serial.println(")");
  tampilHasilUji(benar);
  bunyiPenilaian(benar);
  kodeBerjalan = "";
  sedangMenungguPenilaian = true;
  waktuPenilaianTerakhir = millis();
}

// ---------- selesaikan satu huruf di mode latih ----------
// Dipanggil saat jeda huruf (360 ms tanpa ketukan) setelah kode terkumpul.
void selesaikanHurufLatih() {
  char hasil = decodeKode(kodeBerjalan);
  if (hasil != '?') {
    teksTerbentuk += hasil;
    Serial.print("Huruf: ");
    Serial.println(hasil);
  } else {
    Serial.print("Kode tidak dikenal: ");
    Serial.println(kodeBerjalan);
  }
  kodeBerjalan = "";
  tampilLatih();
}

// ---------- klasifikasi lama tekan menjadi titik atau garis ----------
char klasifikasiElemen(unsigned long durasiMs) {
  return (durasiMs < AMBANG_GARIS_MS) ? '.' : '-';
}

void setup() {
  Serial.begin(BAUD_SERIAL);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  pinMode(PIN_BUZZER, OUTPUT);
  randomSeed(analogRead(34));
  Wire.begin(PIN_SDA_LCD, PIN_SCL_LCD);
  lcd.init();
  lcd.backlight();
  tampilLcd("Latihan Kode", "Morse ESP32");
  Serial.println("Alat latihan kode Morse - ESP32 + buzzer + tombol + LCD I2C");
  Serial.println("Mode: LATIH (tahan tombol 3 detik untuk ganti ke UJI)");
  delay(1500);
  tampilLatih();
}

void loop() {
  unsigned long sekarang = millis();

  // ----- baca tombol dengan debounce -----
  bool ditekanSekarang = (digitalRead(PIN_TOMBOL) == LOW);
  if (ditekanSekarang != tombolDitekanSebelumnya) {
    waktuDebounceTerakhir = sekarang;
  }
  if (sekarang - waktuDebounceTerakhir >= DEBOUNCE_MS) {
    if (ditekanSekarang != tombolDitekan) {
      tombolDitekan = ditekanSekarang;
      if (tombolDitekan) {
        // Tombol mulai ditekan: catat waktu, bunyikan buzzer.
        waktuTekanMulai = sekarang;
        bunyiMulai();
      } else {
        // Tombol dilepas: matikan buzzer, ukur lama tekan.
        bunyiBerhenti();
        unsigned long durasiTekan = sekarang - waktuTekanMulai;
        waktuLepasTerakhir = sekarang;
        if (durasiTekan >= TAHAN_GANTI_MODE_MS) {
          // Tahan lebih dari 3 detik: ganti mode (bukan garis).
          gantiMode();
        } else if (!sedangMenungguPenilaian) {
          // Ketukan biasa: klasifikasi jadi titik atau garis.
          char elemen = klasifikasiElemen(durasiTekan);
          kodeBerjalan += elemen;
          Serial.print("Elemen: ");
          Serial.print(elemen);
          Serial.print(" (");
          Serial.print(durasiTekan);
          Serial.println(" ms)");
          if (modeSaatIni == MODE_LATIH) {
            tampilLatih();
          } else {
            tampilUji();
          }
        }
      }
    }
  }
  tombolDitekanSebelumnya = ditekanSekarang;

  // ----- mode uji: tampilkan huruf target berikutnya setelah 1 detik -----
  if (modeSaatIni == MODE_UJI && sedangMenungguPenilaian &&
      sekarang - waktuPenilaianTerakhir >= JEDA_TARGET_BARU_MS) {
    targetBaru();
  }

  // ----- jeda huruf: 360 ms tanpa ketukan, kode terkumpul -> decode -----
  if (kodeBerjalan.length() > 0 && !tombolDitekan &&
      sekarang - waktuLepasTerakhir >= JEDA_HURUF_MS) {
    if (modeSaatIni == MODE_LATIH) {
      selesaikanHurufLatih();
    } else if (!sedangMenungguPenilaian) {
      nilaiJawabanUji();
    }
  }

  // ----- mode latih: jeda kata 840 ms -> tambah spasi ke teks -----
  if (modeSaatIni == MODE_LATIH && kodeBerjalan.length() == 0 &&
      teksTerbentuk.length() > 0 && !teksTerbentuk.endsWith(" ") &&
      !tombolDitekan &&
      sekarang - waktuLepasTerakhir >= JEDA_KATA_MS) {
    teksTerbentuk += " ";
    tampilLatih();
  }
}
