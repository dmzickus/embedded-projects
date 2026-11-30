from phew import server, connect_to_wifi
import machine
import json
from secrets import WIFI_SSID, WIFI_PASS  # secrets.py (gitignored)

ip = connect_to_wifi(WIFI_SSID, WIFI_PASS)

led_green = machine.Pin(15, machine.Pin.OUT)
led_red = machine.Pin(0, machine.Pin.OUT)

print("connected to IP ", ip)

@server.route("/api/toggle-led", methods=["GET"])
def toggle_led(request):
    led_red.toggle()
    return json.dumps({"message" : "LED is now " + str(led_red.value())}), 200, {"Content-Type": "application/json"}

@server.route("/api/temperature", methods=["GET"])
def get_temperature(request):
    adc = machine.ADC(4)  # Use ADC pin GP4
    conversion_factor = 3.3 / (65535)  # ADC conversion factor
    sensor_value = adc.read_u16() * conversion_factor
    sensor_value = sensor_value * 1.8 + 32	#convert to superior units
    temperature = 27 - (sensor_value - 0.706) / 0.001721  # Convert sensor value to temperature (formula may vary)
    
    return json.dumps({"temperature" : temperature}), 200, {"Content-Type": "application/json"}

@server.route("/api/control-led", methods=["POST"])
def ledCommand(request):
    print(request.form["ledRed"], request.form["ledGreen"])
    led_red.value(int(request.form["ledRed"]))
    led_green.value(int(request.form["ledGreen"]))
    #led_red.value(0)
    return json.dumps({"message" : "Command sent successfully!"}), 200, {"Content-Type": "application/json"}

@server.catchall()
def catchall(request):
    return json.dumps({"message" : "URL not found!"}), 404, {"Content-Type": "application/json"}

server.run()