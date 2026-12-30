import ssl, time
import paho.mqtt.client as mqtt

HUB = "kel10iothub.device.azure-devices.net"
DEVICE_ID = "Occupancy-Kel10"
SAS_TOKEN_ASLI = "SharedAccessSignature sr=kel10iothub.device.azure-devices.net%2Fdevices%2FOccupancy-Kel10&sig=%2Fd2%2Fuv0gDEySVNsutXAyRr0eD%2BEP7ECYrHXeBJMR6hg%3D&se=1798598696"

def on_connect(client, userdata, flags, rc):
    print(f"[CONNECT] rc={rc}")
    if rc == 0:
        target_topic = "devices/PerangkatLain/messages/events/"
        print(f"[TEST ACL] Mencoba publish ke topik orang lain: {target_topic}")
        client.publish(target_topic, '{"seq":999,"occupancy":99}', qos=1)

def on_disconnect(client, userdata, rc):
    print(f"[DISCONNECT] Koneksi diputus oleh Azure IoT Hub (ACL), rc={rc}")

client = mqtt.Client(client_id=DEVICE_ID, protocol=mqtt.MQTTv311)
client.username_pw_set(
    username=f"{HUB}/{DEVICE_ID}/?api-version=2021-04-12",
    password=SAS_TOKEN_ASLI
)
client.tls_set(cert_reqs=ssl.CERT_REQUIRED)
client.on_connect = on_connect
client.on_disconnect = on_disconnect

client.connect(HUB, 8883, 60)
client.loop_start()
time.sleep(6)
client.loop_stop()