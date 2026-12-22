# Sound reactive lamp: instructions for AI agents

The single source of agent instructions for this repo. `CLAUDE.md` only imports it. Keep it short and true; how the firmware behaves and is used belongs in [README.md](README.md).

**Coming from another repo** (for example home-automation) to change, configure or update a lamp? Follow [docs/integrating-agents.md](docs/integrating-agents.md): where a change belongs, recipes, settings over HTTP and unattended releases over WiFi.

## What this is

Firmware for ESP32 lamps with a WS2812B strip (Arduino framework, built with PlatformIO). Several lamps with different numbers of LEDs share it. It works with Home Assistant, which runs in the owner's separate home-automation repo. It was written for a Node-RED master ([super_lamp_network](https://github.com/rbaltasar/super_lamp_network)), and can still be built for it.

## Decisions (owner, 2026-12-22)

- **Own firmware, not ESPHome or WLED**, to keep the effects and music modes. This is an exception to ADR-0007 of home-automation.
- **Home Assistant over MQTT discovery**: on/off, colour and brightness only.
- **The old master protocol** (handshake, lamp IDs, `id_mask`, UDP music) stays in the code behind a build option, off by default.
- **One firmware for every lamp.** The number of LEDs, the current of the power supply and the name are stored in the lamp and set on its web page.
- **Releases go over WiFi**, by the lamp's web page or one command from the Mac, and a firmware that can't get back on the network is rolled back. USB is for the first flash and for rescue.
- **On power-up** the lamp switches on at once with the default warm colour at full brightness, with or without network.
- **No Home Assistant work here.** This repo ends at the lamp and its MQTT contract; the integration is done in the home-automation repo.

## Where things are

| File | Contents |
|---|---|
| `lamp_network_slave.ino` | Setup, main loop, WiFi. The old master's part is under `LEGACY_MASTER` |
| `config.h` | Pins, timeouts, defaults, limits |
| `network_credentials.h` | WiFi, web login and broker. Git-ignored; copy it from `network_credentials.example.h` |
| `LampConfig.*` | Settings stored in the lamp: name, room, `num_leds()`, power supply |
| `LightState.*`, `HomeAssistantProtocol.*`, `Slug.h` | The light and the MQTT messages. No Arduino code: unit-tested in `test/` |
| `HomeAssistantHandler.*` | Connection with the broker |
| `LED_controller.*` | Owns the strip; smooth changes of the light, and the effects |
| `LampWebServer.*`, `LampWebPage.h` | Web page, settings, updates |
| `FirmwareGuard.*` | Goes back to the previous firmware if a new one does not work |
| `LED_Static_Effects.*`, `LED_Music_Effects.*` | The effects. Only used with the old master for now |
| `MQTTHandler.*`, `UDPHandler.*`, `CommunicationHandler.h` | Old master, only in `lamp_legacy` |
| `common_datatypes.h` | `lamp_status`, the state shared by the old master's modules |
| `tools/` | `ota` (release), `test-broker`, `version.py` (used by the build), `legacy_master/` (simulators) |
| `docs/home-assistant.md` | The MQTT contract. Update it with every change of the messages |
| `docs/integrating-agents.md` | Guide to extend, configure and release the firmware. Update it when settings, `/status` or `tools/ota` change |

## Rules

1. **No secrets in git.** This repo is public: no passwords, WiFi names or personal details of the home in tracked files or commit messages, and never print the contents of `network_credentials.h`. A built `firmware.bin` contains those credentials: never publish or commit one.
2. **Ask before touching the real world**: before flashing over USB, changing a lamp's settings, and connecting anything to the live broker or Home Assistant. **Exception (owner, 2026-12-22): a release over WiFi needs no question once `pio test -e native` and both builds pass.** Changes of rule 4 and of the credentials still do.
3. **Never block the main loop.** LEDs, network and updates share it: use timestamps, not `delay()`. The lamp must always work as a lamp without WiFi, broker or Home Assistant.
4. **Don't break the way back in.** After the first flash, a release that breaks WiFi or the update server means opening the lamp. Treat changes to WiFi, updates, partitions or rollback as risky and test them on a lamp within reach of a USB cable. The partition table can only be changed over USB.
5. **UDP packets arrive in another task.** Hand data to the main loop through the queue, never directly.
6. **8-bit LED indexes**: at most 255 LEDs.
7. **Ask, don't assume.** For two or more open decisions use the `grill` skill (`.claude/skills/grill/`).
8. **Commit only when asked.** Work on a branch, not on `master`.
9. **Simple over industrial.** It is a hobby project: say what was left out instead of building for every edge case.
10. **Say what was really tested**: built, unit-tested, or seen on a real lamp.

## Build and test

| Command | What it does |
|---|---|
| `pio test -e native` | Unit tests, on the computer |
| `pio run -e lamp`, `pio run -e lamp_legacy` | Build. Run both after changing shared code |
| `pio run -e lamp -t upload` | Flash over USB (rule 2) |
| `tools/ota <host>.local` | Release over WiFi and check it (allowed once the tests pass, rule 2); `--status` only reads |
| `tools/test-broker start`, `sub`, `pub`, `stop` | Broker for tests in Docker |

- Two builds at the same time delete each other's files: give one of them another folder with `PLATFORMIO_BUILD_DIR`.
- The versions are pinned in `platformio.ini`: ArduinoJson 6 (not 7), ESP32 Arduino core 2.x.
