import ssl
import paho.mqtt.client as mqtt

HUB = "kel10iothub.azure-devices.net"
DEVICE_ID = "Occupancy-Kel10"

def on_connect(client, userdata, flags, rc):
    if rc == 0:
        print("[BERHASIL] Terhubung ke broker")
    else:
        print(f"[DITOLAK] Koneksi gagal, kode rc={rc} (Not Authorized / 401)")

client = mqtt.Client(client_id=DEVICE_ID, protocol=mqtt.MQTTv311)
client.username_pw_set(
    username=f"{HUB}/{DEVICE_ID}/?api-version=2021-04-12",
    password="SharedAccessSignature sr=SALAH&sig=SALAH&se=9999999999"
)
client.tls_set(cert_reqs=ssl.CERT_REQUIRED)
client.on_connect = on_connect

print("Mencoba konek dengan SAS Token SALAH...")
client.connect(HUB, 8883, 60)
client.loop_start()

import time
time.sleep(5)
client.loop_stop()