# Penghitung Okupansi Ruangan yang Menjaga Privasi (Kelompok 10)

Sistem IoT *end-to-end* untuk menghitung arus keluar-masuk ruangan secara *real-time* tanpa kamera (menjaga privasi sesuai prinsip minimisasi data). Menggunakan dua sensor jarak Time-of-Flight (VL53L0X) yang diproses dengan *Finite State Machine* (FSM) di *edge* (ESP8266), validasi aktivitas menggunakan sensor PIR, kontrol aktuator lampu melalui relay, serta integrasi ke **Azure IoT Hub** dan **Node-RED Dashboard 2.0**.

- **Mata Kuliah:** Sistem Tertanam dan IoT — Topik 4
- **Institusi:** Teknik Komputer, Fakultas Teknologi Informasi, Universitas Andalas
- **Azure IoT Hub / Device ID:** `kel10iothub` / `Occupancy-Kel10`

---

## Struktur Repositori

```text
room-occupancy-iot-kel10/
├── firmware/
│   └── kodetopik4_kel4.ino   # Kode Arduino ESP8266 (FSM, ToF A/B, PIR, relay, store-and-forward)
├── cloud-config/
│   └── flows.json            # Ekspor flow Node-RED Dashboard 2.0
├── AI_USAGE.md               # Pengungkapan penggunaan alat bantu AI
└── README.md                 # Dokumentasi proyek
