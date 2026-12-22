# Sound reactive lamp: instructions for AI agents

The single source of agent instructions for this repo. `CLAUDE.md` only imports it. Keep it short and true; how the firmware behaves and is used belongs in [README.md](README.md).

## What this is

Firmware for ESP32 lamps with a WS2812B strip (Arduino framework, built with PlatformIO). Several lamps with different numbers of LEDs share it. It was written for a Node-RED master ([super_lamp_network](https://github.com/rbaltasar/super_lamp_network)); it is moving to Home Assistant, which runs in the owner's separate home-automation repo.

## Decisions (owner, 2026-12-22)

Agreed; an item marked *to build* is not in the code yet. Remove the mark when it is.

- **Own firmware, not ESPHome or WLED**, to keep the effects and music modes. This is an exception to ADR-0007 of home-automation.
- **Home Assistant over MQTT discovery**: on/off, colour and brightness only. *To build.*
- **The old master protocol** (handshake, lamp IDs, `id_mask`, UDP music) stays in the code behind a build option, off by default. *To build.*
- **One firmware for every lamp.** The number of LEDs and the name are stored in the lamp and set on its web page. *To build.*
- **Releases go over WiFi**, by the lamp's web page or one command from the Mac, and a firmware that can't get back on the network is rolled back. USB is for the first flash and for rescue. *To build.*
- **On power-up** the lamp switches on at once with the default warm colour at middle brightness, with or without network. *To build.*
- **No Home Assistant work here.** This repo ends at the lamp and its MQTT contract; the integration is done in the home-automation repo.

## Where things are

| File | Contents |
|---|---|
| `lamp_network_slave.ino` | Setup, main loop, WiFi, switching between modes |
| `config.h` | Pins, timeouts, defaults |
| `common_datatypes.h` | `lamp_status`, the state shared by all modules; modes and UDP messages |
| `MQTTHandler.*`, `UDPHandler.*` | The two `CommunicationHandler`s: commands, and music |
| `LED_controller.*` | Owns the strip; runs the current mode |
| `LED_Static_Effects.*`, `LED_Music_Effects.*` | The effects |
| `OTA_updater_ESP32.*` | Web server for updates |
| `network_credentials.h` | WiFi and passwords. Git-ignored; copy it from `network_credentials.example.h` |
| `test/` | Tools that simulate the old master (not automatic tests) |

## Rules

1. **No secrets in git.** This repo is public: no passwords, WiFi names or personal details of the home in tracked files or commit messages, and never print the contents of `network_credentials.h`. A built `firmware.bin` contains those credentials: never publish or commit one.
2. **Ask before touching the real world**: before flashing or updating a lamp, and before connecting anything to the live broker or Home Assistant.
3. **Never block the main loop.** LEDs, network and updates share it: use timestamps, not `delay()`. The lamp must always work as a lamp without WiFi, broker or Home Assistant.
4. **Don't break the way back in.** After the first flash, a release that breaks WiFi or the update server means opening the lamp. Treat changes to WiFi, updates, partitions or rollback as risky and test them on a lamp within reach of a USB cable. The partition table can only be changed over USB.
5. **UDP packets arrive in another task.** Hand data to the main loop through the queue, never directly.
6. **8-bit LED indexes**: at most 255 LEDs.
7. **Ask, don't assume.** For two or more open decisions use the `grill` skill (`.claude/skills/grill/`).
8. **Commit only when asked.** Work on a branch, not on `master`.
9. **Simple over industrial.** It is a hobby project: say what was left out instead of building for every edge case.
10. **Say what was really tested**: built, unit-tested, or seen on a real lamp.

## Build

`pio run -e minilamp` builds and `pio run -e minilamp -t upload` flashes over USB. The other environments are in `platformio.ini`. Library and platform versions are pinned: ArduinoJson 6 (not 7), ESP32 Arduino core 2.x.
