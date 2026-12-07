# Smart Home — FreeRTOS

Dashboard HTML/CSS/JavaScript murni, server Express, dan sketch Arduino ESP32.

## Laptop (Windows)
1. Instal Node.js versi LTS jika belum tersedia.
2. Buka terminal pada folder ini. Jalankan `npm install`, lalu `npm start`.
3. Buka `http://localhost:3000` di browser.
4. Jalankan `ipconfig` pada terminal lain, lihat IPv4 adapter Wi-Fi yang aktif.
5. Laptop dan ESP32 harus berada di jaringan lokal yang sama (Wi-Fi 2,4 GHz untuk ESP32 klasik). Jika muncul permintaan firewall, izinkan Node.js pada jaringan Private yang tepercaya. Jangan membuka port ke internet.

## ESP32
1. Buka `esp32/smart_home/smart_home.ino` di Arduino IDE.
2. Ubah `ssid`, `password`, dan `serverUrl` (pakai IPv4 laptop, bukan localhost).
3. Instal library DHT sensor library, Adafruit Unified Sensor, ESP32Servo bila belum ada. WiFi, HTTPClient dan FreeRTOS berasal dari Arduino core ESP32.
4. Pertahankan pin lama: DHT11 GPIO4, relay IN1 GPIO26 dan IN2 GPIO27, sensor hujan DO GPIO33, servo PWM GPIO18. Pertahankan sumber daya yang sudah sesuai.
5. Upload ke ESP32 pengontrol, buka Serial Monitor 115200. HTTP POST: 201 berarti data diterima.

## Uji tanpa ESP32
Di PowerShell, ketika server berjalan:
```
$body = @{id=1; sensorValid=$true; suhu=32.5; kelembapan=67; hujan=$true; kipas=$true; servo=0} | ConvertTo-Json
Invoke-RestMethod -Uri http://localhost:3000/api/sensor -Method Post -ContentType 'application/json' -Body $body
```
Data uji akan muncul pada dashboard. Restart server untuk menghapus data simulasi sebelum pengujian fisik.

## Catatan
- 4 task, 4 queue kapasitas satu. Data lama boleh dilewati. ID Q3/Q4 dicocokkan agar hasil berasal dari siklus yang sama.
- Task D mengurus Wi-Fi; Task A/B/C tidak menunggu jaringan. Timeout HTTP dikonfigurasi agar percobaan komunikasi tidak berlangsung tanpa batas normal.
- Server menghitung rata-rata dari sampel suhu valid di 100 pesan terakhir. Riwayat hanya berada di RAM dan hilang saat restart.
- Dashboard polling tiap 2 detik. Online berarti paket diterima dalam 10 detik terakhir, bukan pengukuran kondisi fisik atau status tiap task.
- Perintah aktuator bukan hasil pengukuran gerakan aktual.
- HTTP tanpa autentikasi hanya untuk jaringan lokal tepercaya. Tidak untuk publik.
- Sintaks JS dan logika handler diuji; server HTTP Express dan kompilasi ESP32 belum diuji langsung dalam lingkungan pembuatan paket.
