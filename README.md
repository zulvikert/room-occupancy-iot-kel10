# Penghitung Okupansi Ruangan yang Menjaga Privasi (Kelompok 10)

Sistem IoT *end-to-end* untuk menghitung arus keluar-masuk ruangan secara *real-time* tanpa kamera (menjaga privasi sesuai prinsip minimisasi data). Menggunakan dua sensor jarak Time-of-Flight (VL53L0X) yang diproses dengan *Finite State Machine* (FSM) di *edge* (ESP8266), validasi aktivitas menggunakan sensor PIR, kontrol aktuator lampu melalui relay, serta integrasi ke **Azure IoT Hub** dan **Node-RED Dashboard 2.0**.

- **Mata Kuliah:** Sistem Tertanam dan IoT — Topik 4
- **Institusi:** Teknik Komputer, Fakultas Teknologi Informasi, Universitas Andalas
- **Azure IoT Hub / Device ID:** `kel10iothub` / `Occupancy-Kel10`

---

## Struktur Repositori

```text
├── cloud-config/
│   └── flows.json                 # Alur Node-RED (Azure IoT Hub, Filter Anti-Replay, & Dashboard 2.0)
├── docs/
│   └── Data_Eksperimen_Topik4_IoT_Room_Occupancy_Counter.pdf  # Laporan data eksperimen & bukti pengujian
├── firmware/
│   └── kodetopik4_kel4.ino        # Kode sumber ESP8266 (FSM, 2x VL53L0X, PIR, Relay, MQTT/TLS, Store-and-Forward)
├── tests/
│   ├── uji1a_auth_salah.py        # Uji 1A: Penolakan kredensial/SAS Token salah (rc=5)
│   ├── uji1b_tls_valid.py         # Uji 1B: Koneksi aman TLSv1.3 ke Azure IoT Hub (rc=0)
│   ├── uji2_acl.py                # Uji 2: Isolasi topik/ACL antar perangkat (rc=7)
│   └── uji3_replay.py             # Uji 3: Simulasi serangan replay (seq duplikat)
├── AI_USAGE.md                    # Dokumentasi penggunaan AI dalam pengerjaan proyek
└── README.md                      # Ringkasan dan panduan proyek
