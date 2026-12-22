# Home Assistant contract

What a lamp offers over MQTT, for whoever integrates it. The lamp uses Home Assistant's
[MQTT discovery](https://www.home-assistant.io/integrations/mqtt/#mqtt-discovery) and the JSON schema of the
[MQTT light](https://www.home-assistant.io/integrations/light.mqtt/), so no YAML is needed for it to appear.

## What Home Assistant needs

1. The MQTT integration, with discovery on (the default).
2. A login for the lamps in the broker. Preferably one of their own, not a person's.
3. In this repo's `network_credentials.h`: the address of the broker and that login. Then release it with `tools/ota`.

**The lamp appears by itself** as soon as it connects to the broker. Its entity is `light.` and its name, for example
`light.cocina_1` for "Cocina 1", in the room set on its web page. The name and the room are only suggestions: once the
light exists, change them in Home Assistant.

If a lamp is retired, publish an empty retained message to its discovery topic to remove it.

## Topics

`<id>` is the MAC address in lower case, without separators. It never changes, so renaming a lamp does not create a
second light.

| Topic | Direction | Retained | Content |
|---|---|---|---|
| `homeassistant/light/lamp_<id>/config` | From the lamp | Yes | Discovery |
| `lamp/<id>/set` | To the lamp | No | Command |
| `lamp/<id>/state` | From the lamp | Yes | State, after every command |
| `lamp/<id>/availability` | From the lamp | Yes | `online` or `offline` (last will: about 20 seconds after a power cut) |
| `homeassistant/status` | To the lamp | No | On `online`, the lamp sends its discovery, availability and state again |

## Messages

Command. Every field is optional, and a missing one keeps its value:

```json
{"state": "ON", "brightness": 128, "color": {"r": 255, "g": 218, "b": 107}, "transition": 2}
```

- `state`: `ON` or `OFF`. `brightness` and colors: 0 to 255. Brightness 0 switches the lamp off.
- A command with only a color or a brightness does not switch on a lamp that is off. Home Assistant always sends `state`.
- `transition`: seconds, up to 300. Without it, 0.4 seconds.
- An invalid message changes nothing. The lamp answers with its state in any case.

State:

```json
{"state": "ON", "brightness": 128, "color_mode": "rgb", "color": {"r": 255, "g": 218, "b": 107}}
```

## Behaviour to know in automations

- **After a power cut the lamp switches on** (warm color, full brightness) and reports it. It does not remember its last
  state. An automation that wants it off at night has to switch it off when it becomes available again.
- With Home Assistant or the broker down, the lamp keeps its light. Its plug or wall switch always works.
- Effects and music are not available in this version.

## For the home-automation repo

- ADR-0007 there says that self-built nodes use ESPHome. This lamp is an exception, decided by the owner on 2026-12-22 to
  keep its effects and music modes. It should be recorded there.
