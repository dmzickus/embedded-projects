# mfx450_remote

ESPHome firmware that lets Home Assistant control a **Magnavox MFX 450** surround receiver (c. 2000), which has no network, no HDMI and, in my case, no remote.

Write-up: [The $50 Thrift-Store Surround System](https://dylanzickus.com/thrift-surround/)

**Status: in progress (Dec 2026).** Volume, mute and standby work from HA. Waking it and selecting a source from the ESP don't work yet (see below).

## How it works

Instead of an IR LED, the ESP32 is wired straight into the receiver's IR receiver module and injects demodulated RC-5 frames on its output line, so the front-panel microcontroller thinks the remote was pressed.

| ESP32 | Receiver front board |
|---|---|
| GPIO18 → 1 kΩ | 7403 (GP1U28X IR receiver) pin 1, signal out |
| GND | 7403 pin 3, ground |
| GPIO19 (jumper to GPIO18) | sniffer, reads the same line |

GPIO18 is open-drain and only ever pulls the line low; the 1 kΩ limits current against the receiver's 5 V pull-up. The ESP32 is powered from USB, not from the receiver.

## RC-5 codes (found with a Flipper Zero)

| Function | System (address) | Command |
|---|---|---|
| Volume up / down | 16 | 16 / 17 |
| Mute | 16 | 13 |
| Standby (off) | 17 | 12 |
| Select TV input (also wakes it) | 0 | 63 |
| Select CD input (also wakes it) | 20 | 63 |

Volume runs 0-50. The receiver gives no feedback, so the ESP tracks volume itself; **Resync Volume** steps to 0 and back up to the slider value.

## Home Assistant entities

Power switch, Volume slider, Volume Up/Down and Mute buttons, Source select (TV/CD), Resync Volume, two tuning numbers (Step Gap, Repeat Frames), and two diagnostic text sensors (Last RC5, Last Raw) from the sniffer. Two HA actions, `send_rc5` and `send_rc5_toggle`, send arbitrary codes for testing.

## Open problems

- **Source select from the ESP is ignored.** The same codes work from the Flipper, and volume/mute/standby work from the ESP. Tried 1-3 repeated frames, both toggle-bit values and the extended field bit. Next step: capture the Flipper's frames with the GPIO19 sniffer and replay them exactly.
- **Volume steps get dropped** when sent too fast; Step Gap tunes the spacing.
- The front-panel volume encoder reads oddly (its common pin sits near 2.5 V), so I dropped emulating it in favour of IR injection.

## Setup

Copy `secrets.example.yaml` to your ESPHome `secrets.yaml` and fill it in, then install `mfx450-remote.yaml` from the ESPHome dashboard.
