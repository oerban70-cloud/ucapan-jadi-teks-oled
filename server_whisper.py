#!/usr/bin/env python3
"""Server Whisper kecil untuk proyek Ucapan Jadi Teks OLED.

ESP32 mengirim audio PCM16 mentah (16 kHz, mono, little-endian)
lewat HTTP POST ke /transcribe. Server ini mengubahnya menjadi
teks Bahasa Indonesia dengan faster-whisper (model small) lalu
mengembalikan teks polos (text/plain) ke ESP32 untuk tampil
di OLED.

Jujur: ESP32 tidak mengenali bahasa sendiri. Pengenalan ucapan
terjadi di PC ini, jadi PC dan WiFi harus menyala dan ada jeda
beberapa detik. Ini bukan alat bantu dengar medis.

Cara menjalankan:
    pip install faster-whisper
    python3 server_whisper.py
Lalu isi SERVER_URL di sketch dengan alamat IP PC ini, contoh
http://192.168.1.10:8765/transcribe
"""
import io
import wave
from http.server import BaseHTTPRequestHandler, HTTPServer

from faster_whisper import WhisperModel

HOST = "0.0.0.0"
PORT = 8765
SAMPLE_RATE_HZ = 16000
MODEL_NAME = "small"
LANGUAGE = "id"

print("Memuat model Whisper '%s' ..." % MODEL_NAME)
model = WhisperModel(MODEL_NAME, device="cpu", compute_type="int8")
print("Model siap. Mendengarkan di port %d" % PORT)


class TranscribeHandler(BaseHTTPRequestHandler):
    def do_POST(self):
        if self.path != "/transcribe":
            self.send_response(404)
            self.end_headers()
            self.wfile.write(b"tidak ditemukan")
            return
        length = int(self.headers.get("Content-Length", 0))
        raw = self.rfile.read(length)
        # Bungkus PCM16 mentah jadi WAV di memori (stdlib saja),
        # faster-whisper yang mendekodenya.
        buf = io.BytesIO()
        with wave.open(buf, "wb") as wav:
            wav.setnchannels(1)
            wav.setsampwidth(2)
            wav.setframerate(SAMPLE_RATE_HZ)
            wav.writeframes(raw)
        buf.seek(0)
        segments, _info = model.transcribe(
            buf, language=LANGUAGE, beam_size=1)
        text = "".join(seg.text for seg in segments).strip()
        print("Hasil:", text)
        body = text.encode("utf-8")
        self.send_response(200)
        self.send_header("Content-Type", "text/plain; charset=utf-8")
        self.send_header("Content-Length", str(len(body)))
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, format, *args):
        pass  # diamkan log bawaan, hasil transkripsi sudah dicetak


if __name__ == "__main__":
    HTTPServer((HOST, PORT), TranscribeHandler).serve_forever()
