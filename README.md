# Sound reactive lamp (slave)

Firmware for an ESP32 that controls a WS2812 LED strip. Several lamps are controlled by a master over
MQTT (modes, colors, brightness) and UDP multicast (music effects).

Without WiFi, broker or master, the lamp switches on after 15 seconds and works as a normal lamp. It keeps
trying to connect in the background.

## Setup

1. Copy `network_credentials.example.h` to `network_credentials.h` and fill in the WiFi network and the login
   for software updates. This file is ignored by git: never commit it.
2. Set the IP address of the MQTT broker (`mqtt_server`) in `MQTTHandler.h`.
3. The LED strip is connected to pin 21 (`LED_PIN` in `config.h`).

## Build

With [PlatformIO](https://platformio.org), which also installs the right library versions. Each lamp has its
own environment, with its number of LEDs:

| Environment | LEDs |
|---|---|
| `lamp` | 60 |
| `minilamp` | 38 |
| `christmas` | 50 |
| `lamp_100` | 100 |

```bash
pio run -e minilamp -t upload
```

With the Arduino IDE, the folder must be called `lamp_network_slave`, and `NUM_LEDS` is set in `config.h`.
Use PubSubClient 2.8, ArduinoJson 6 (not 7) and FastLED. ESP32 core 3.x has not been tested.

### Software updates over WiFi

Once the master has assigned an ID, the lamp offers an update page at `http://lamp<ID + 1>.local`. The page
shows the number of LEDs of the installed firmware. Upload `.pio/build/<environment>/firmware.bin`. Updates are
not available during the music modes.

The connection is not encrypted, so do not reuse an important password. To upload with a script, add the
header `X-OTA-Update`:

```bash
curl -u USER:PASSWORD -H "X-OTA-Update: 1" -F "update=@.pio/build/minilamp/firmware.bin" http://lamp1.local/update
```

## Modes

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

## MQTT protocol

All payloads are JSON, except the alive messages. `id_mask` selects the lamps: bit 0 for the lamp with ID 0,
bit 1 for ID 1, etc. IDs go from 0 to 7. Lamps ignore these messages until they get an ID.

### Received by the lamp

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

### Sent by the lamp

| Topic | Payload | Description |
|---|---|---|
| `lamp_network/connected` | IP address | Connected to the broker |
| `lamp_network/initcomm_tx` | `mac`, `ip`, `rst_0`, `rst_1` | Handshake: request an ID. Repeated every 3 seconds until it is answered |
| `lamp_network/alive_tx` | ID | Sent every 30 seconds |

If there is no `alive_rx` message for 90 seconds, the lamp keeps its current mode and starts the handshake again.

## UDP protocol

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

## Test tools

The `test` folder contains tools to simulate the master. The lamps must already be in a music mode.

- `udp_client.py` sends any UDP message, `udp_server.py` prints the received ones. Both need Python 3.
- `UDPMasterSimulator.cpp` sends a sequence of colors. Build it with `make` (needs Boost). The IP addresses are
  defined in the source code.
