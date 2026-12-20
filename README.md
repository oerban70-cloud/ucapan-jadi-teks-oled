# Ucapan Jadi Teks OLED - ESP32 + Mic INMP441 + OLED SSD1306

Tekan tombol, bicara empat detik, dan kalimatmu muncul sebagai
teks Bahasa Indonesia di layar OLED. Cocok sebagai alat bantu
membaca percakapan di rumah.

**Video YouTube (Short):** https://youtube.com/shorts/eE5dER6sOjs
**Video tutorial lengkap:** https://www.youtube.com/watch?v=ohPfqIZzQd8
**Channel:** Sagalana - https://www.youtube.com/@sagalana8347

![Skema rangkaian](schematic.png)

## Jujur dulu: cara kerjanya

ESP32 **tidak** mengenali bahasa sendiri. Mic INMP441 menangkap
suara, ESP32 merekam 4 detik audio PCM 16 kHz saat tombol
ditekan, lalu mengirimnya lewat WiFi ke server Whisper kecil di
PC (`server_whisper.py` di repo ini). Teks hasil transkripsi
dikirim balik dan tampil di OLED.

Artinya alat ini **butuh WiFi dan PC server yang menyala**, ada
**jeda beberapa detik**, dan ini **bukan alat bantu dengar
medis**. Desain dan kode terverifikasi compile, belum dites
fisik sebagai satu alat jadi.

## Komponen

- ESP32 DevKit
- Mic digital I2S INMP441
- OLED SSD1306 128x64 I2C (alamat 0x3C)
- Tombol push-to-talk
- LED + resistor 220 ohm
- PC di jaringan WiFi yang sama untuk server Whisper

## Tabel wiring

| Komponen | Pin komponen | Ke ESP32 |
|---|---|---|
| INMP441 | VDD | 3V3 |
| INMP441 | GND | GND |
| INMP441 | L/R | GND (kanal kiri) |
| INMP441 | WS | GPIO25 |
| INMP441 | SCK | GPIO26 |
| INMP441 | SD | GPIO33 |
| OLED SSD1306 | VCC | 3V3 |
| OLED SSD1306 | GND | GND |
| OLED SSD1306 | SDA | GPIO21 |
| OLED SSD1306 | SCL | GPIO22 |
| Tombol | kaki 1 | GPIO32 (pull-up internal) |
| Tombol | kaki 2 | GND |
| LED rekam | anoda | GPIO27 lewat resistor 220 ohm |
| LED rekam | katoda | GND |

## Cara menjalankan server Whisper di PC

```
pip install faster-whisper
python3 server_whisper.py
```

Server memakai model `small` dan bahasa Indonesia, mendengarkan
di port 8765. Catat alamat IP PC kamu, misalnya 192.168.1.10.

## Konfigurasi sketch

Buka `UcapanJadiTeksOled/UcapanJadiTeksOled.ino`, isi tiga
konstanta di bagian atas:

- `WIFI_SSID` - nama WiFi kamu
- `WIFI_PASSWORD` - password WiFi kamu
- `SERVER_URL` - contoh `http://192.168.1.10:8765/transcribe`

Library Adafruit SSD1306, Adafruit GFX, dan Adafruit BusIO ada
di folder `libraries/` repo ini (instal lewat Arduino IDE:
Sketch, Include Library, Add .ZIP Library).

## Cara pakai

1. Jalankan `server_whisper.py` di PC.
2. Nyalakan ESP32, tunggu tulisan "Siap." di OLED.
3. Tekan tombol, bicara satu kalimat selama LED menyala
   (4 detik).
4. Tunggu beberapa detik, teksnya tampil di OLED.

Status di OLED: siap, merekam, mengirim, teks hasil, atau gagal
(mic, WiFi, atau server tidak terjangkau).

## Verifikasi compile

Tercompile dengan arduino-cli 1.6.0, board ESP32 Dev Module,
ESP32 core 4.0.0: sketch 1.153.081 byte (87% dari 1.310.720),
RAM global 53.256 byte (16% dari 327.680). Buffer audio 4 detik
PCM16 (128.000 byte) dialokasikan di heap saat runtime.
`server_whisper.py` lolos cek sintaks `python3 -m py_compile`.

## Lisensi

MIT - lihat file LICENSE.
