"""Generate pin-level wiring diagrams (SVG) for the embedded-projects sketches.

Each device = an MCU block on the left, parts on the right, one wire per connection.
Only connections that are in the firmware (or are standard for the part) are drawn.
"""
import html, os, sys

W_COL = {"pwr": "#d62828", "5v": "#e85d04", "gnd": "#222222", "sig": "#1d6fb8", "i2c": "#2a9d8f",
         "pwm": "#8338ec", "ana": "#f4a261"}
FONT = "font-family='ui-monospace,SFMono-Regular,Menlo,Consolas,monospace'"


def svg(dev):
    parts, mcu = dev["parts"], dev["mcu"]
    # MCU pins in the order wires are listed
    pins = []
    for p in parts:
        for mpin, _, _ in p["wires"]:
            if mpin not in pins:
                pins.append(mpin)
    row = 26
    top = 90
    # right-side part layout
    y = top
    for p in parts:
        p["y"] = y
        p["h"] = 34 + row * len(p["wires"])
        y += p["h"] + 22
    mcu_h = max(row * len(pins) + 40, y - top - 22)
    H = max(y, top + mcu_h) + 70
    Wd = 960
    mx, mw = 40, 230
    px, pw = 620, 310
    out = [f"<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 {Wd} {H}' width='{Wd}' height='{H}'>",
           f"<rect width='{Wd}' height='{H}' fill='#ffffff'/>",
           f"<text x='{mx}' y='38' {FONT} font-size='20' font-weight='700' fill='#111'>{html.escape(dev['title'])}</text>",
           f"<text x='{mx}' y='62' {FONT} font-size='12.5' fill='#555'>{html.escape(dev['subtitle'])}</text>"]
    # MCU
    out.append(f"<rect x='{mx}' y='{top}' width='{mw}' height='{mcu_h}' rx='10' fill='#1f2a37' stroke='#111'/>")
    out.append(f"<text x='{mx + 16}' y='{top + 26}' {FONT} font-size='14' font-weight='700' fill='#fff'>{html.escape(mcu)}</text>")
    pin_y = {}
    for i, pn in enumerate(pins):
        yy = top + 52 + i * row
        pin_y[pn] = yy
        out.append(f"<circle cx='{mx + mw}' cy='{yy}' r='4.5' fill='#f1c40f' stroke='#111'/>")
        out.append(f"<text x='{mx + mw - 12}' y='{yy + 4}' {FONT} font-size='12.5' text-anchor='end' fill='#fff'>{html.escape(pn)}</text>")
    # parts + wires
    lane = 0
    for p in parts:
        out.append(f"<rect x='{px}' y='{p['y']}' width='{pw}' height='{p['h']}' rx='8' fill='#f5f7fa' stroke='#333'/>")
        out.append(f"<text x='{px + 14}' y='{p['y'] + 22}' {FONT} font-size='13' font-weight='700' fill='#111'>{html.escape(p['name'])}</text>")
        for j, (mpin, ppin, kind) in enumerate(p["wires"]):
            yy = p["y"] + 46 + j * row
            col = W_COL[kind]
            out.append(f"<circle cx='{px}' cy='{yy}' r='4.5' fill='{col}' stroke='#111'/>")
            out.append(f"<text x='{px + 12}' y='{yy + 4}' {FONT} font-size='12.5' fill='#222'>{html.escape(ppin)}</text>")
            x1, y1 = mx + mw, pin_y[mpin]
            xm = mx + mw + 40 + (lane % 14) * 20
            lane += 1
            out.append(f"<path d='M{x1 + 5},{y1} H{xm} V{yy} H{px - 5}' fill='none' stroke='{col}' stroke-width='2.2' "
                       f"stroke-linejoin='round' opacity='0.9'/>")
        if p.get("note"):
            out.append(f"<text x='{px}' y='{p['y'] + p['h'] + 14}' {FONT} font-size='11' fill='#666'>{html.escape(p['note'])}</text>")
    # legend + notes
    ly = H - 40
    lx = mx
    for k, lab in [("pwr", "3V3"), ("5v", "5V/VIN"), ("gnd", "GND"), ("sig", "digital"), ("pwm", "PWM"), ("ana", "analog"), ("i2c", "I²C")]:
        if any(w[2] == k for p in parts for w in p["wires"]):
            out.append(f"<line x1='{lx}' y1='{ly}' x2='{lx + 22}' y2='{ly}' stroke='{W_COL[k]}' stroke-width='3'/>")
            out.append(f"<text x='{lx + 28}' y='{ly + 4}' {FONT} font-size='12' fill='#333'>{lab}</text>")
            lx += 40 + 8 * len(lab) + 18
    if dev.get("footer"):
        out.append(f"<text x='{mx}' y='{H - 16}' {FONT} font-size='11' fill='#666'>{html.escape(dev['footer'])}</text>")
    out.append("</svg>")
    return "\n".join(out)


DEVICES = {
 "smart-home/dylan_light_knob": dict(
    title="dylan_light_knob: wiring", mcu="ESP32 DevKit",
    subtitle="Rotary encoder (KY-040) + DHT11, MQTT to Home Assistant. Pins from the firmware.",
    parts=[
     dict(name="Rotary encoder (KY-040)", wires=[("GPIO14", "CLK", "sig"), ("GPIO27", "DT", "sig"), ("GPIO26", "SW", "sig"),
                                                 ("3V3", "+", "pwr"), ("GND", "GND", "gnd")],
          note="CLK on an interrupt; internal pull-ups"),
     dict(name="DHT11 temp/humidity", wires=[("GPIO4", "DATA", "sig"), ("3V3", "VCC", "pwr"), ("GND", "GND", "gnd")]),
     dict(name="Status LED", wires=[("GPIO2", "onboard LED", "sig")], note="on-board; blinks during OTA flashing"),
    ], footer="Power: USB 5V into the DevKit."),
 "smart-home/bathroom_mqtt_quicker_door": dict(
    title="bathroom_mqtt_quicker_door: wiring", mcu="ESP8266 (NodeMCU)",
    subtitle="Door reed switch + DHT11, MQTT to Home Assistant. Pins from the firmware.",
    parts=[
     dict(name="Door reed switch", wires=[("D3 / GPIO0", "lead 1", "sig"), ("GND", "lead 2", "gnd")],
          note="INPUT_PULLUP: closed = LOW (door shut)"),
     dict(name="DHT11 temp/humidity", wires=[("D4 / GPIO2", "DATA", "sig"), ("3V3", "VCC", "pwr"), ("GND", "GND", "gnd")]),
    ], footer="GPIO0/GPIO2 are boot-strap pins: the reed must not hold GPIO0 low at power-up."),
 "smart-home/alarm_panel": dict(
    title="alarm_panel: wiring", mcu="ESP32 DevKit",
    subtitle="Door alarm: analog keypad, reed switch, status LEDs, buzzer. Pins from the firmware.",
    parts=[
     dict(name="4x4 analog keypad (1-wire)", wires=[("GPIO13", "OUT", "ana"), ("3V3", "VCC", "pwr"), ("GND", "GND", "gnd")],
          note="resistor ladder: one voltage per key"),
     dict(name="Door reed switch", wires=[("GPIO25", "lead 1", "sig"), ("GND", "lead 2", "gnd")], note="INPUT_PULLUP"),
     dict(name="LEDs (each via resistor to GND)", wires=[("GPIO27", "green: disarmed", "sig"), ("GPIO12", "yellow: armed", "sig"),
                                                       ("GPIO14", "red: wrong PIN / alarm", "sig")]),
     dict(name="Passive buzzer", wires=[("GPIO26", "+", "pwm"), ("GND", "-", "gnd")], note="driven with tone()"),
    ], footer="Note: GPIO13 is on ADC2, which can't be read while Wi-Fi is on; this sketch is offline."),
 "smart-home/egg_timer_proto": dict(
    title="egg_timer_proto: wiring", mcu="ESP32 DevKit",
    subtitle="Rotary-encoder egg timer with a 16x2 I2C LCD and buzzer. Pins from the firmware.",
    parts=[
     dict(name="Rotary encoder (KY-040)", wires=[("GPIO13", "CLK", "sig"), ("GPIO12", "DT", "sig"), ("GPIO14", "SW", "sig"),
                                                 ("3V3", "+", "pwr"), ("GND", "GND", "gnd")]),
     dict(name="16x2 LCD + I2C backpack (0x27)", wires=[("GPIO21", "SDA", "i2c"), ("GPIO22", "SCL", "i2c"),
                                                         ("VIN (5V)", "VCC", "5v"), ("GND", "GND", "gnd")],
          note="ESP32 default I2C pins"),
     dict(name="Passive buzzer", wires=[("GPIO33", "+", "pwm"), ("GND", "-", "gnd")]),
    ], footer="Heads-up: GPIO12 is a boot-strap pin. A KY-040's on-board pull-up holds it HIGH at reset, which can stop some ESP32s booting."),

 "smart-home/led_living_room_v2": dict(
    title="led_living_room_v2: wiring", mcu="ESP8266 (NodeMCU)",
    subtitle="Analog RGB strip as an MQTT light. Pins from the firmware.",
    parts=[
     dict(name="Analog RGB strip (common anode)", wires=[("VIN (5V)", "+5V (via inline switch)", "5v"), ("D8 / GPIO15", "R", "pwm"),
                                                       ("D7 / GPIO13", "G", "pwm"), ("D6 / GPIO12", "B", "pwm")],
          note="GPIOs sink each color directly, on purpose"),
     dict(name="Status LED", wires=[("D4 / GPIO2", "onboard LED", "sig")]),
    ], footer="Deliberate experiment: no MOSFETs or resistors between the pins and the strip. The switch also lets the pins float so the ESP will accept a flash."),
 "rtc-clock/rtcDimmable": dict(
    title="rtcDimmable (RTC clock): wiring", mcu="Arduino Mega 2560",
    subtitle="DS3231 real-time clock + 20x4 I2C LCD + three buttons. Pins from the firmware.",
    parts=[
     dict(name="DS3231 RTC module", wires=[("D20 / SDA", "SDA", "i2c"), ("D21 / SCL", "SCL", "i2c"), ("5V", "VCC", "5v"), ("GND", "GND", "gnd")]),
     dict(name="20x4 LCD + I2C backpack (0x27)", wires=[("D20 / SDA", "SDA", "i2c"), ("D21 / SCL", "SCL", "i2c"), ("5V", "VCC", "5v"), ("GND", "GND", "gnd")],
          note="shares the I2C bus with the RTC"),
     dict(name="Buttons (other leg to GND)", wires=[("D2", "mode / screen", "sig"), ("D3", "increment", "sig"), ("D4", "decrement", "sig")],
          note="INPUT_PULLUP: pressed = LOW"),
    ], footer="The LDR auto-dimming (A0 -> PWM 9) is commented out in this version."),
}

if __name__ == "__main__":
    root = sys.argv[1]
    for rel, dev in DEVICES.items():
        p = os.path.join(root, rel, "wiring.svg")
        open(p, "w").write(svg(dev))
        print("wrote", p)
