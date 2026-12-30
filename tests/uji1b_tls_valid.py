import ssl, json, time
import paho.mqtt.client as mqtt

HUB = "kel10iothub.device.azure-devices.net"
DEVICE_ID = "Occupancy-Kel10"
SAS_TOKEN_ASLI = "SharedAccessSignature sr=kel10iothub.device.azure-devices.net%2Fdevices%2FOccupancy-Kel10&sig=%2Fd2%2Fuv0gDEySVNsutXAyRr0eD%2BEP7ECYrHXeBJMR6hg%3D&se=1798598696" 

def on_connect(client, userdata, flags, rc):
    print(f"[CONNECT] rc={rc}")
    if rc == 0:
        payload = json.dumps({
            "seq": 100,
            "occupancy": 2,
            "relay": 1,
            "pir": 0,
            "event": "PERIODIC"
        })
        topic = f"devices/{DEVICE_ID}/messages/events/"
        info = client.publish(topic, payload, qos=1)
        info.wait_for_publish()
        print(f"[KIRIM] {payload}")

client = mqtt.Client(client_id=DEVICE_ID, protocol=mqtt.MQTTv311)
client.username_pw_set(
    username=f"{HUB}/{DEVICE_ID}/?api-version=2021-04-12",
    password=SAS_TOKEN_ASLI
)
client.tls_set(cert_reqs=ssl.CERT_REQUIRED)
client.on_connect = on_connect

client.connect(HUB, 8883, 60)
client.loop_start()
time.sleep(5)
client.loop_stop()