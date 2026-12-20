/*
 * Ucapan Jadi Teks OLED - ESP32 + Mic INMP441 + OLED SSD1306
 *
 * Video YouTube (Short): https://youtube.com/shorts/eE5dER6sOjs
 * Video tutorial lengkap: https://www.youtube.com/watch?v=ohPfqIZzQd8
 * Channel: Sagalana - https://www.youtube.com/@sagalana8347
 *
 * PENTING - KEJUJURAN ALAT:
 * ESP32 TIDAK mengenali bahasa sendiri. Mic INMP441 menangkap
 * suara, ESP32 merekam 4 detik saat tombol ditekan, lalu audio
 * PCM dikirim lewat WiFi ke server Whisper kecil di PC
 * (server_whisper.py di repo ini). Teks hasil transkripsi
 * Bahasa Indonesia dikirim balik dan tampil di OLED.
 * Alat ini BUTUH WiFi dan PC server yang menyala, ada jeda
 * beberapa detik, dan BUKAN alat bantu dengar medis.
 * Desain dan kode terverifikasi compile, belum dites fisik
 * sebagai satu alat jadi.
 *
 * Wiring (persis schematic.png):
 *   INMP441 VDD -> 3V3, GND -> GND, L/R -> GND (kanal kiri)
 *   INMP441 WS  -> GPIO25, SCK -> GPIO26, SD -> GPIO33
 *   OLED SSD1306 -> VCC 3V3, GND, SDA GPIO21, SCL GPIO22 (0x3C)
 *   Tombol push-to-talk -> GPIO32 ke GND (pull-up internal)
 *   LED indikator rekam -> GPIO27 lewat resistor 220 ohm,
 *                          katoda ke GND
 *
 * Konfigurasi wajib diisi: WIFI_SSID, WIFI_PASSWORD, SERVER_URL
 * (alamat PC yang menjalankan server_whisper.py).
 * Library: Adafruit SSD1306 + Adafruit GFX + Adafruit BusIO
 * (zip-nya ada di folder libraries/ repo ini).
 */

#include <Wire.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <ESP_I2S.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>

// ===================== KONFIGURASI (isi sendiri) =====================
const char *WIFI_SSID = "NamaWiFiKamu";
const char *WIFI_PASSWORD = "PasswordWiFiKamu";
const char *SERVER_URL = "http://192.168.1.10:8765/transcribe";

// ===================== PIN (persis skema) =====================
const int PIN_I2S_WS = 25;    // INMP441 WS
const int PIN_I2S_SCK = 26;   // INMP441 SCK (BCLK)
const int PIN_I2S_SD = 33;    // INMP441 SD (data masuk)
const int PIN_OLED_SDA = 21;  // OLED SDA
const int PIN_OLED_SCL = 22;  // OLED SCL
const int PIN_TOMBOL = 32;    // tombol push-to-talk ke GND
const int PIN_LED = 27;       // LED rekam lewat resistor 220 ohm

// ===================== KONSTANTA =====================
const int OLED_LEBAR = 128;
const int OLED_TINGGI = 64;
const int OLED_ALAMAT = 0x3C;
const uint32_t SAMPLE_RATE_HZ = 16000;          // Whisper: 16 kHz mono
const int DURASI_REKAM_DETIK = 4;
const size_t JUMLAH_SAMPEL = SAMPLE_RATE_HZ * DURASI_REKAM_DETIK;
const size_t UKURAN_BUFFER_BYTE = JUMLAH_SAMPEL * sizeof(int16_t);  // 128000
const int GESER_SAMPEL = 14;                    // int32 I2S -> int16 PCM
const int UKURAN_BACA_SAMPEL = 512;             // sampel per potongan baca
const unsigned long BATAS_WIFI_MS = 20000;
const int BATAS_HTTP_MS = 30000;
const int KARAKTER_PER_BARIS = 21;              // OLED 128px, font 6px
const int BARIS_TEKS_MAKS = 5;

Adafruit_SSD1306 oled(OLED_LEBAR, OLED_TINGGI, &Wire, -1);
I2SClass I2S;
int16_t *bufferPcm = nullptr;

// Tampilkan status singkat di OLED.
void tampilStatus(const char *baris1, const char *baris2) {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println(baris1);
  if (baris2 != nullptr) {
    oled.println();
    oled.println(baris2);
  }
  oled.display();
}

// Tampilkan teks hasil transkripsi, dibungkus per kata dan
// dipotong rapi bila melebihi layar.
void tampilTeks(const String &teks) {
  oled.clearDisplay();
  oled.setTextSize(1);
  oled.setTextColor(SSD1306_WHITE);
  oled.setCursor(0, 0);
  oled.println("Teks:");
  int baris = 0;
  int awal = 0;
  while (awal < (int)teks.length() && baris < BARIS_TEKS_MAKS) {
    int akhir = awal + KARAKTER_PER_BARIS;
    if (akhir >= (int)teks.length()) {
      akhir = teks.length();
    } else {
      int spasi = teks.lastIndexOf(' ', akhir);
      if (spasi > awal) akhir = spasi;
    }
    String potong = teks.substring(awal, akhir);
    potong.trim();
    oled.println(potong);
    awal = akhir + 1;
    baris++;
  }
  oled.display();
}

bool sambungWifi() {
  tampilStatus("Menyambung WiFi...", WIFI_SSID);
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  unsigned long mulai = millis();
  while (WiFi.status() != WL_CONNECTED) {
    if (millis() - mulai > BATAS_WIFI_MS) return false;
    delay(250);
  }
  return true;
}

bool mulaiMikrofon() {
  I2S.setPins(PIN_I2S_SCK, PIN_I2S_WS, -1, PIN_I2S_SD);
  return I2S.begin(I2S_MODE_STD, SAMPLE_RATE_HZ,
                   I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO);
}

// Rekam 4 detik: baca sampel int32 dari INMP441, geser dan
// clamp menjadi PCM16 mono di buffer heap.
bool rekamAudio() {
  tampilStatus("Merekam 4 detik...", "Bicara sekarang");
  digitalWrite(PIN_LED, HIGH);
  int32_t potongan[UKURAN_BACA_SAMPEL];
  size_t terisi = 0;
  while (terisi < JUMLAH_SAMPEL) {
    size_t mau = JUMLAH_SAMPEL - terisi;
    if (mau > UKURAN_BACA_SAMPEL) mau = UKURAN_BACA_SAMPEL;
    size_t terbaca = I2S.readBytes((char *)potongan,
                                   mau * sizeof(int32_t));
    size_t sampelTerbaca = terbaca / sizeof(int32_t);
    if (sampelTerbaca == 0) {
      digitalWrite(PIN_LED, LOW);
      return false;
    }
    for (size_t i = 0; i < sampelTerbaca; i++) {
      int32_t nilai = potongan[i] >> GESER_SAMPEL;
      if (nilai > 32767) nilai = 32767;
      if (nilai < -32768) nilai = -32768;
      bufferPcm[terisi + i] = (int16_t)nilai;
    }
    terisi += sampelTerbaca;
  }
  digitalWrite(PIN_LED, LOW);
  return true;
}

// Kirim PCM mentah ke server Whisper, terima teks polos.
bool kirimKeServer(String &teksHasil) {
  tampilStatus("Mengirim ke server...", "Whisper di PC");
  HTTPClient http;
  http.setTimeout(BATAS_HTTP_MS);
  if (!http.begin(SERVER_URL)) return false;
  http.addHeader("Content-Type", "application/octet-stream");
  int kode = http.POST((uint8_t *)bufferPcm, UKURAN_BUFFER_BYTE);
  if (kode != HTTP_CODE_OK) {
    http.end();
    return false;
  }
  teksHasil = http.getString();
  http.end();
  teksHasil.trim();
  return teksHasil.length() > 0;
}

void prosesSatuUcapan() {
  if (!rekamAudio()) {
    tampilStatus("Gagal merekam", "Cek mic INMP441");
    return;
  }
  if (WiFi.status() != WL_CONNECTED && !sambungWifi()) {
    tampilStatus("Gagal: WiFi putus", "Cek SSID/password");
    return;
  }
  String teks;
  if (!kirimKeServer(teks)) {
    tampilStatus("Gagal: server", "PC + Whisper menyala?");
    return;
  }
  tampilTeks(teks);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_TOMBOL, INPUT_PULLUP);
  pinMode(PIN_LED, OUTPUT);
  digitalWrite(PIN_LED, LOW);
  Wire.begin(PIN_OLED_SDA, PIN_OLED_SCL);
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_ALAMAT)) {
    Serial.println("OLED tidak ditemukan di 0x3C");
    while (true) delay(1000);
  }
  bufferPcm = (int16_t *)malloc(UKURAN_BUFFER_BYTE);
  if (bufferPcm == nullptr) {
    tampilStatus("Gagal: memori", "Buffer PCM 128KB");
    while (true) delay(1000);
  }
  if (!mulaiMikrofon()) {
    tampilStatus("Gagal: mic I2S", "Cek pin 25/26/33");
    while (true) delay(1000);
  }
  if (!sambungWifi()) {
    tampilStatus("WiFi belum sambung", "Tetap bisa coba");
    delay(1500);
  }
  tampilStatus("Siap.", "Tekan tombol, bicara");
}

void loop() {
  if (digitalRead(PIN_TOMBOL) == LOW) {
    delay(30);  // anti-bouncing sederhana
    if (digitalRead(PIN_TOMBOL) == LOW) {
      prosesSatuUcapan();
      while (digitalRead(PIN_TOMBOL) == LOW) delay(10);
      delay(300);
      tampilStatus("Siap.", "Tekan tombol, bicara");
    }
  }
  delay(10);
}
