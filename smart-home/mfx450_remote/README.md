# mfx450_remote

ESPHome firmware that lets Home Assistant control a **Magnavox MFX 450** surround receiver (c. 2000), which has no network, no HDMI and, in my case, no remote.

Write-up: [The $50 Thrift-Store Surround System](https://dylanzickus.com/thrift-surround/)

**Status: working (Dec 2026).** Power, wake, TV/CD source, mute and absolute volume all work from Home Assistant. It's wired into Music Assistant as the power and volume control of the "Living Room Speakers" AirPlay player, which Alexa and Spotify Connect also drive.

## How it works

Instead of an IR LED, the ESP32 is wired straight into the receiver's IR receiver module and injects demodulated RC-5 frames on its output line, so the front-panel microcontroller thinks the remote was pressed.

| ESP32 | Receiver front board |
|---|---|
| GPIO23 → 1 kΩ | 7403 (GP1U28X IR receiver) pin 1, signal out |
| GPIO19 → 100 kΩ | 7403 pin 1 too: sniffer, reads the same line |
| GPIO34 ← 100 kΩ / 100 kΩ divider | 7403 pin 1: IR Line Voltage (analog), the line's health |
| GND | 7403 pin 3, ground |

GPIO23 is open-drain and only ever pulls the line low; the 1 kΩ limits current against the receiver's 5 V pull-up. The 100 kΩ keeps the sniffer from loading the line. The ESP32 is powered from USB, not from the receiver, and the resistors sit on a small breadboard so no joint at the ESP takes strain. With both pins on pin 1, the sniffer sees the real IR module *and* the ESP's own frames.

The drive was on GPIO18 until that pin died in December 2026 after a resistor lead broke loose. If the receiver ever ignores everything (Flipper included), check the joints on pin 1 first: a flaky connection there is what took it down.

## RC-5 codes (found with a Flipper Zero)

| Function | System (address) | Command |
|---|---|---|
| Volume up / down | 16 | 16 / 17 |
| Mute | 16 | 13 |
| Standby (off) | 17 | 12 |
| Select TV input (also wakes it) | 0 | 63 |
| Select CD input (also wakes it) | 20 | 63 |

## What the receiver actually wants

Getting from "volume works" to "everything works" was mostly learning how this receiver reads its remote:

- **Toggle bit.** Every new press flips RC-5's toggle bit; repeated frames with the same toggle mean the button is held. The firmware does the same, so back-to-back presses are never mistaken for a hold.
- **Source and power keys must be held.** The receiver ignores fewer than 5 frames (~0.5 s) of TV/CD select, so a short burst did nothing. 7 frames (Repeat Frames) works every time, from standby or on.
- **Fast taps get dropped.** Separate taps faster than about one every 0.4 s lose the odd press, and a burst of extra presses at volume 0 made the next ones flaky. The Flipper does the same if you tap it fast. The frames themselves were fine: the sniffer counted 546/546 clean decodes on the wire during a run that lost steps.
- **Holds are exact.** Holding volume moves 1 step on the first frame, waits ~0.5 s, then 1 step per frame: `steps = frames - 4`. Verified at 2, 3, 6 and 16 steps.

So every volume change is **one press**: a single tap for 1 step, a hold of `N + 4` frames for N steps. A 15-step change takes about 2 s.

## Volume tracking

The receiver gives no feedback, so the ESP tracks volume (0-50) itself and re-anchors it:

- **Max Volume** (default 35) caps every change. The receiver trips its protection above about 40.
- **Override Volume Limit** (switch, off by default) raises the cap for the Volume slider and the Roku remote to **Override Max Volume** (default 40). It never comes back on after an ESP reboot, standby clears it, and turning it off pulls the volume back down to Max Volume. Volume Percent (Music Assistant, Alexa, Spotify) always stays capped at Max Volume.
- **Wake Volume** (default 15) is where a wake lands, whatever it was left at.

- **Resync** holds Volume Down for 56 frames (always reaches 0), waits 3 s, then holds back up to the tracked value.
- The resync runs **just before standby**: hold to 0, back up to Wake Volume, then standby. The receiver keeps its volume through standby, so waking is instant and music starts at the right level with no sweep. Power on while already on only re-selects TV.
- **Changes are coalesced.** Setting Volume only sets a target; one loop moves the receiver toward the latest target. A fast slider drag from Spotify or Music Assistant becomes one or two holds instead of a queue of them (four quick changes took 15 frames).
- Setting **Volume 0** is always exact (same long hold down).

## Home Assistant entities

| Entity | What it does |
|---|---|
| Power (switch) | Wake on TV + resync / standby. State survives ESP reboots without sending anything at boot |
| Volume (0-50) | Absolute volume, clamped to Max Volume |
| Volume Percent (0-100) | Volume as a percentage of Max Volume, for Music Assistant, Alexa and Spotify (100% = 35) |
| Max Volume, Wake Volume | Volume cap (35) and the level a wake lands on (15) |
| Override Volume Limit (switch), Override Max Volume | Safeguard override: lifts the cap to Override Max Volume (40) for the Volume slider and the Roku remote; off by default, cleared by standby |
| Muted (switch) | Volume-0 mute: remembers the volume, holds to 0, unmute holds back up. Never uses the toggling MUTE key, so it can't end up inverted |
| Source (TV/CD) | Input select; also wakes it |
| Volume Up / Down, Mute, Resync Volume | Buttons. Mute sends the receiver's own MUTE toggle |
| Step Gap, Hold Offset, Repeat Frames | Tuning (300 ms, 4, 7) |
| Last RC5, Last NEC, Last Raw, Frames Sent / Seen / Decoded, Reset Counters | Sniffer diagnostics |
| IR Line Voltage | Resting level of the IR line (healthy about 4-5 V). A sag toward 2 V is the failure that made the receiver ignore every remote in Dec 2026 |
| Hold IR Line Low (switch) | Holds the line low for a multimeter check, auto-off after 2 min |

HA actions: `send_rc5` (addr, cmd, frames) sends one press or hold, `send_rc5_toggle` sets the toggle bit explicitly, `hold_line_low` turns on the Hold IR Line Low switch.

The ESPHome remote transmitter needs `non_blocking: false` (2025.11+ defaults to non-blocking), and the multimeter hold is sent in 30 ms chunks so it doesn't trip the watchdog.

## Roku TV remote passthrough

The TV's Roku remote is IR (NEC, address `0xC7EA`), and pointed at the TV it also reaches the receiver's IR window, so the sniffer on pin 1 decodes it. Volume Up / Down / Mute on the Roku remote now drive the receiver, with no Home Assistant in the loop.

| Roku key | First frame | Held repeats |
|---|---|---|
| Volume Up | `0x0F` | `0x8F` |
| Volume Down | `0x10` | `0x90` |
| Mute | `0x20` | `0xA0` |

- **Live holds.** Holding a key, the Roku re-sends the whole frame about every 108 ms with bit 7 set. Right after each Roku frame ends, in the ~40 ms gap before the next, the ESP sends one RC-5 volume frame, keeping the same toggle bit for the whole hold. The receiver sees one held key and auto-repeats exactly like its own remote, so the volume moves while you hold, not after you let go.
- **Tracking.** Volume / rx_vol update per frame with the same `frames - Hold Offset` rule, and frames stop at the cap (Max Volume, or Override Max Volume while the override is on).
- **Mute** sends the receiver's own MUTE toggle once the remote has been quiet for 200 ms, so it never collides with a Roku frame.
- Ignored while the receiver is off or while an HA volume move is running; HA volume moves wait for the Roku remote to go quiet.
- `idle: 10ms` on the receiver: the ESP32 RMT ends a capture on any level held longer than `idle`, so the old 6 ms cut off NEC's 9 ms header mark and nothing decoded.
- The count can drift by a step on long holds (the Roku repeats a little faster than the 114 ms the hold rule was measured at). The resync before standby re-anchors it.

## Music Assistant

In Music Assistant's Home Assistant plugin, expose the Power switch (power controls) and Volume Percent (volume controls). Then on the AirPlay player, set Power control → the Power switch, Volume control → Volume Percent, Mute → fake. Starting the player wakes the receiver on the TV input; its volume slider drives the receiver.

Set the player's **announce volume** strategy to "Do not adjust volume": raising and restoring it would cost two slow volume holds per announcement.

**Mute:** while the player is streaming, Music Assistant sends mute to the AirPlay output, which does nothing over optical. "Fake" mute makes MA mute by setting the volume to 0 instead. A Home Assistant automation turns a mute into pause while music is playing (unmute resumes), so only TV and movies use the volume-0 mute.

**Spotify:** with the Spotify Connect plugin's volume set to "Sync Spotify app volume", the app's slider drives the receiver. Right after a transfer or resume it can overshoot for a few seconds before settling.

**Tested end to end (Dec 2026):** a Spotify track played from standby. The receiver wakes on TV immediately and MA starts playing about 4 s later. The resync holds the volume at 0 and then climbs back, so the set level is reached about 11 s after the play command. (That was before the resync moved to standby; now it starts at the wake volume.) The player is exposed to Alexa for on/off and volume.

## Known limitations

- The receiver gives no feedback, so front-panel or other-remote use (e.g. a Flipper) isn't seen. HA's power and volume state stay stale until the next command or resync.
- If the receiver loses mains power, the ESP doesn't know. Frames Seen stays at 0 while Frames Sent climbs, which is the quickest way to spot it.
- Once, the receiver's front-panel microcontroller locked up and ignored all IR (the Flipper too). Unplugging it fixed that. The sniffer still saw every frame, which ruled out the wiring.

## If it stops responding

Work through these in order. Each step splits the problem in half, and most need only a multimeter.

1. **Is the receiver on?** Mains off looks exactly like a dead IR line: Frames Sent climbs and Frames Seen stays at 0.
2. **Try the Flipper** (RC-5, system 16, volume up), pointed at the receiver.
   - Works: the receiver is fine, so the problem is on the ESP side. Go to step 5.
   - Doesn't work: the receiver is ignoring all IR. Go to step 3.
3. **Check IR Line Voltage** in HA, or measure the breadboard row with the pin 1 wire to GND. It should sit around 4-5 V.
   - Around 2 V or lower: something is dragging the line down. Pull the ESP's wires off pin 1 and measure again. An unpowered ESP or a loose resistor lead does this.
   - Still low with the ESP off it: unplug the receiver for 30 s; then reseat the pin 1 wire (that brought it back in Dec 2026).
   - Still low: open the box. Reflow 7403 (IR module) pins 1-3, and check 7419/7421, the two small buffer transistors between the module and the front-panel chip. Clean the flux with isopropyl alcohol.
4. **Front panel dead too, or the receiver ignores IR while the line looks fine:** power it up in service mode (hold Bass + Treble while plugging in), then power cycle. That cleared a locked-up front-panel chip once.
5. **ESP side.** Reset Counters, send `send_rc5` (16, 16, 6 frames).
   - Frames Seen = 0: the listener isn't on the line (wiring) or the receiver is off.
   - Frames Seen = Frames Sent but nothing happens: turn on **Hold IR Line Low** and measure:
     - GPIO23 pin to GND should be ~0.3 V. If it stays high, the pin may be dead; move the drive to another free GPIO and change `remote_transmitter` pin.
     - Both legs of the 1 kΩ: the line side should drop to ~0.4 V. If both legs read the same low voltage, the resistor isn't actually in the IR line's row.
6. **After any fix,** press **Resync Volume** so HA's number matches the receiver again.

### Prevention

- Never leave a bare resistor lead or wire end loose near the receiver: heat-shrink every joint, and strain-relieve the wires where they leave the box.
- Keep the ESP powered. An unpowered ESP32 pulls the IR line low through its protection diodes, and the receiver goes deaf to every remote.
- Don't add pull-ups to 5 V or transistor drivers on this line; plain 1 kΩ open-drain drive plus a 100 kΩ listener is what works.

## Setup

Copy `secrets.example.yaml` to your ESPHome `secrets.yaml` and fill it in, then install `mfx450-remote.yaml` from the ESPHome dashboard.
