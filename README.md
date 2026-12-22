# Sound reactive lamp (slave)

Firmware for ESP32 lamps with a WS2812B LED strip. Each lamp appears in Home Assistant as a light, with on/off, color
and brightness, over MQTT. It has a web page for its settings and for software updates.

The lamp switches on as soon as it gets power, with a warm color at full brightness. It does not need WiFi, a broker
or Home Assistant for that, and keeps trying to connect in the background.

The music and light effects need the old Node-RED master: see [Old master](#old-master).

## Setup

1. Install [PlatformIO](https://platformio.org): `pipx install platformio`. It downloads the right library versions.
2. Copy `network_credentials.example.h` to `network_credentials.h` and fill it in: WiFi, login for the web page, and
   MQTT broker. Git ignores this file: never commit it. The compiled firmware contains these passwords: never share it.
3. The LED strip is connected to pin 21 (`LED_PIN` in `config.h`).
4. Flash the lamp over USB, only the first time:

   ```bash
   pio run -e lamp -t upload
   ```

   The strip can need more than 2 A, too much for a USB port: do not feed it from the computer.
5. Open the web page and set the name, the room, the number of LEDs and the current of the power supply. A new lamp is called `Lamp` and the end of its
   MAC address, for example `http://lamp-ee38.local`. The serial monitor (`pio device monitor`) shows the address.

The same firmware is used for all lamps. The settings are stored in the lamp and survive the updates.

### Power supply

A strip at full white needs up to 60 mA for each LED, and the ESP32 up to 400 mA more. The lamp dims itself when a
color needs more than its power supply can give, so it needs to know the current on the label of the supply. It assumes
1 A until you set it. With a higher value than the real one, the lamp restarts when it is bright. After such a restart it
stays very dim until it is switched off and on.

## Software updates over WiFi

```bash
tools/ota cocina-1.local
```

It builds the firmware, installs it and checks that the lamp runs it. `tools/ota cocina-1.local --status` only shows the
state of the lamp. You can also upload `.pio/build/lamp/firmware.bin` on the web page.

**A bad firmware is undone.** A new firmware is on trial until it is connected to the WiFi with its web page running for
10 seconds. If that does not happen in 3 minutes, or the lamp restarts before, it goes back to the previous firmware.

- If the WiFi password is going to change, install a firmware with the new one just before. If the lamp goes back
  because the new network is not there yet, or you forgot it, use USB.
- The connection is not encrypted: do not reuse an important password.
- If a lamp cannot be reached at all, flash it over USB as the first time. Its settings are kept.

## Home Assistant

See [docs/home-assistant.md](docs/home-assistant.md) for the messages and what Home Assistant needs.

## Development

```bash
pio test -e native                 # unit tests, on the computer
tools/test-broker start            # MQTT broker in Docker, to test without the real one
```

With the Arduino IDE, the folder must be called `lamp_network_slave`, and `fw_version.h` with a line
`#define FW_VERSION "..."` is needed. This has not been tested.

## Old master

The `lamp_legacy` environment builds the lamp for the Node-RED master of
[super_lamp_network](https://github.com/rbaltasar/super_lamp_network), instead of Home Assistant. Several lamps are
controlled over MQTT (modes, colors, brightness) and UDP multicast (music effects). Without an answer from the master,
the lamp switches on after 15 seconds. The web page works too, except during the music modes.

```bash
tools/ota cocina-1.local --env lamp_legacy
```

Since the change to Home Assistant, this version is only known to build: it has not been tested on a lamp.

### Modes

| Mode | Description |
|---|---|
| 0 | Off |
| 1 | On, with the default color |
| 4 | Brightness depends on the ambient light |
| 10-27 | Light effects: 10 + `StaticMode` in `common_datatypes.h` |
| 100 | Music: bubbles |
| 101 | Music: energy bar |
| 102 | Music: energy bar with a fixed color gradient |

From mode 100 on, the lamp is controlled over UDP. The MQTT connection is kept open, and MQTT messages are still
processed.

### MQTT protocol

All payloads are JSON, except the alive messages. `id_mask` selects the lamps: bit 0 for the lamp with ID 0,
bit 1 for ID 1, etc. IDs go from 0 to 7. Lamps ignore these messages until they get an ID.

#### Received by the lamp

| Topic | Payload | Description |
|---|---|---|
| `lamp_network/initcommrx` | `mac`, `id`, `mode` | Answer to the handshake: assigns an ID and the initial mode |
| `lamp_network/alive_rx` | any | The master is alive |
| `lamp_network/mode_request` | `id_mask`, `mode` | Change the mode |
| `lamp_network/light_color` | `id_mask`, `R`, `G`, `B` | Color [0-255] |
| `lamp_network/light_intensity` | `id_mask`, `intensity` | Brightness in mode 1, from 1 to 10 (brightest). 0 is almost off |
| `lamp_network/light_intensity_increase` | `id_mask` | One step brighter |
| `lamp_network/light_intensity_decrease` | `id_mask` | One step darker |
| `lamp_network/effect_delay` | `id_mask`, `delay` | Pause of the effect, in units of 10 ms. Also number of balls (1-10) and meteor size |
| `lamp_network/effect_speed` | `id_mask`, `speed` | Speed of the effect [0-100] |
| `livingroom_node/light` | `light` | Ambient light, for mode 4 |

#### Sent by the lamp

| Topic | Payload | Description |
|---|---|---|
| `lamp_network/connected` | IP address | Connected to the broker |
| `lamp_network/initcomm_tx` | `mac`, `ip`, `rst_0`, `rst_1` | Handshake: request an ID. Repeated every 3 seconds until it is answered |
| `lamp_network/alive_tx` | ID | Sent every 30 seconds |

If there is no `alive_rx` message for 90 seconds, the lamp keeps its current mode and starts the handshake again.

### UDP protocol

The lamps listen to the multicast group `239.1.2.3`, port 7001, only during the music modes. The first byte is
the message type, and every field is one byte. Messages that are too short, or longer than 36 bytes, are ignored.

| Type | Message | Fields after the type |
|---|---|---|
| 0 | Mode select | mode |
| 1 | Synchronization | delay (not used) |
| 4 | Color | mask, R, G, B, amplitude |
| 5 | Color for several lamps | number of elements (up to 6), and for each one: mask, R, G, B, amplitude |
| 7 | Configuration | delay in ms, direction, R, G, B, color increment |

- `mask` works like `id_mask`. The amplitude goes from 0 to 100.
- Direction: 0 up, 1 down, 2 from the middle to the ends, 3 from the ends to the middle.
- The color and the color increment of the configuration are used in mode 102.
- Every 5 seconds, each lamp sends its ID (one byte) to port 7002 of the master.
- After 15 seconds without messages, the lamp goes back to mode 1.

### Test tools

The `tools/legacy_master` folder contains tools to simulate the master. The lamps must already be in a music mode.

- `udp_client.py` sends any UDP message, `udp_server.py` prints the received ones. Both need Python 3.
- `UDPMasterSimulator.cpp` sends a sequence of colors. Build it with `make` (needs Boost). The IP addresses are
  defined in the source code.
