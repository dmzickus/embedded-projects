# embedded-projects

Microcontroller firmware I've written since 2024, mostly ESP32/ESP8266 devices for my apartment's Home Assistant setup, which talk MQTT to a Mosquitto broker.

Each device in `smart-home/` (and the RTC clock) has a `wiring.svg`: a pin-level diagram generated from the pin definitions in its firmware by [`tools/wiring.py`](tools/wiring.py).

Credentials never live in the code. Each networked sketch includes a gitignored `secrets.h`, so copy `secrets.example.h` to `secrets.h` before flashing.

## smart-home/: devices in daily use
| Sketch | Board | What it does |
|---|---|---|
| [`dylan_light_knob`](smart-home/dylan_light_knob) ([wiring](smart-home/dylan_light_knob/wiring.svg)) | ESP32 | Rotary encoder, button and DHT11 that control a roommate's lights through HA. v3 is an ESP-NOW node on the apartment mesh (Channel 6): no Wi-Fi or MQTT connection and no credentials in the firmware. A gateway bridges its packets to MQTT and pushes OTA updates, and [`mesh-ota.yml`](.github/workflows/mesh-ota.yml) builds it on every push and has Home Assistant flash it. Write-ups: [the knob](https://dylanzickus.com/smart-switch-mount/), [the pipeline](https://dylanzickus.com/mesh-ota/). v2 (Wi-Fi + MQTT with OTA) is in git history. |
| [`led_living_room_v2`](smart-home/led_living_room_v2) ([wiring](smart-home/led_living_room_v2/wiring.svg)) | ESP8266 | Living room RGB strip as an MQTT light: on/off, brightness, color, availability, mDNS and ArduinoOTA |
| [`bathroom_mqtt_quicker_door`](smart-home/bathroom_mqtt_quicker_door) ([wiring](smart-home/bathroom_mqtt_quicker_door/wiring.svg)) | ESP8266 | Bathroom door reed switch plus DHT temp and humidity, with fast door-state reporting |
| [`alarm_panel`](smart-home/alarm_panel) ([wiring](smart-home/alarm_panel/wiring.svg)) | ESP32 | Door alarm: a 16-key keypad read on one analog pin through a resistor ladder, a reed switch, status LEDs, a buzzer, and an arm/disarm PIN with an entry delay |
| [`egg_timer_proto`](smart-home/egg_timer_proto) ([wiring](smart-home/egg_timer_proto/wiring.svg)) | ESP32 | Rotary-encoder egg timer with an I²C LCD. [`home-assistant/`](smart-home/egg_timer_proto/home-assistant) has the HA package for the networked version: dashboard controls, an MQTT-synced countdown, and per-roommate phone alerts. An OLED animation version is in `iterations/`. |
| [`mfx450_remote`](smart-home/mfx450_remote) | ESP32 (ESPHome) | Home Assistant control for a c.2000 Magnavox surround receiver by injecting RC-5 codes straight into its IR receiver's output line: volume, mute, standby, source. In progress: source select doesn't take yet. |
| [`boiler_plate_esp_code`](smart-home/boiler_plate_esp_code) | ESP32 | My starting template for new MQTT devices |

[`smart-home/iterations/`](smart-home/iterations) holds earlier versions of the devices above (LED strip, bathroom sensor, rotary light, alarm), kept to show how they evolved.

## tools/
- `wiring.py`: generates each device's `wiring.svg` from its pin definitions.
- `meshflash.sh`: pushes a `.bin` to an ESP-NOW mesh node through the gateway's OTA portal and waits for the node to confirm. It finds the gateway on the LAN by itself.
- `ha_meshflash.sh`: the Home Assistant side of the `Mesh OTA` workflow. GitHub builds the firmware and publishes it as a release, then pings an HA webhook. HA downloads the `.bin` from that release and runs `meshflash.sh`.

## rtc-clock/
An over-engineered DS3231 clock, built up through several versions: multiple screens, time-since counters, and LDR-based auto dimming. `rtcDimmable` is the latest ([wiring](rtc-clock/rtcDimmable/wiring.svg), Arduino Mega).

## games/
`spike_and_dude`: a tiny side-scrolling jump game on a character LCD, plus a joystick controller test.

## experiments/
Single-purpose bring-up sketches: keypad, reed switch, stepper, LDR, CT clamp, I²C scanner, LCD/OLED, rotary encoder.

## pico-w/
`web_api.py`: a MicroPython ([phew](https://github.com/pimoroni/phew)) REST API on a Raspberry Pi Pico W that toggles LEDs and reads the onboard temperature sensor. Copy `secrets.example.py` to `secrets.py` before using it.

## Related
- Home Assistant configs and the rest of the homelab: [dmzickus/homelab](https://github.com/dmzickus/homelab)
- Write-ups: [dylanzickus.com](https://dylanzickus.com)
