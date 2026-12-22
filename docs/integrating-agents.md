# Guide for agents coming from another repo

For an AI agent that works in another repo (normally home-automation) and needs something from the lamp: a new feature,
a fix, another setting, or a release. It explains how to do the whole job, from the change to a checked lamp.

Read [AGENTS.md](../AGENTS.md) first: **its rules apply to you too**, even if your session started in another repo and
did not load them. This guide does not repeat what is already written elsewhere:

| For | Read |
|---|---|
| Topics, messages, behaviour in automations | [home-assistant.md](home-assistant.md) |
| First flash, wiring, old master | [README.md](../README.md) |
| Decisions, rules, list of files | [AGENTS.md](../AGENTS.md) |

## 1. Decide where the change belongs

Many requests need no new firmware. Take the first row that fits:

| You need | Change | Release? |
|---|---|---|
| Automations, scenes, schedules, another icon or entity name | Home Assistant, in its own repo | No |
| Another name, room or number of LEDs | [Settings of the lamp](#3-change-the-settings-of-a-lamp) | No, but it restarts |
| Another WiFi, broker or login | `network_credentials.h` | [Yes, with care](#changing-the-credentials) |
| Another default colour, power-up brightness or timeout | `config.h`, for all lamps | Yes |
| New entities, effects, messages or behaviour | [Code](#4-change-the-firmware) | Yes |

This repo ends at the lamp and its MQTT contract. Home Assistant configuration never goes here.

## 2. Before you start

**The place.** You need a computer with all of this. If yours lacks something (for example the dev VM of
home-automation), don't work around it: start a session on the owner's Mac, or ask the owner.

- This repo. Until `feature/home-assistant` is merged, `master` has the old firmware: start from the branch that has
  this file.
- PlatformIO. If `pio` is not in the `PATH`, it can be in `~/.local/bin/pio`; `tools/ota` looks there too.
- `network_credentials.h`, filled in. It is not in git, so **a fresh clone or a new worktree does not have it** and does
  not build. Copy it from the main checkout. Never print it, not even to look for a problem.
- To release: the lamp reachable on port 80. `.local` names (mDNS) usually don't cross to another network, VM or
  container: use the IP address there.

```bash
tools/ota cocina-1.local --status    # only reads. Also works with an IP address
```

**Other sessions.** Look for running sessions on this repo before editing, building or releasing. Two sessions in one
checkout overwrite each other's files and builds. Use your own worktree:

```bash
git worktree add -b <branch> ../lamp-<topic> <start branch>
cp network_credentials.h ../lamp-<topic>/
```

**What you may do alone, and what needs the owner's yes** (rule 2 of AGENTS.md):

| Without asking | Ask first |
|---|---|
| Read `/status` | Flash over USB |
| Release over WiFi, once `pio test -e native`, `pio run -e lamp` and `pio run -e lamp_legacy` pass | Release a change of the WiFi, updates, partitions or rollback code (rule 4), or of the credentials |
| | Change the settings of a real lamp |
| | Connect anything to the live broker or Home Assistant |

When you ask, name the lamp, the change and that it will restart at full brightness. This permission is only for the
lamps: your own repo's rules still apply to everything else.

## 3. Change the settings of a lamp

Four settings are stored in each lamp and survive updates: `name` (1 to 32 bytes), `area` (0 to 32 bytes), `leds`
(10 to 255) and `supply`, the current of its power supply in mA (500 to 20000, 1000 by default). **Never set `supply`
above what the label of the supply says: ask the owner.** An accented letter takes 2 bytes. A person uses the web page; an agent uses its HTTP interface:

| Request | Answer |
|---|---|
| `GET /status` | JSON with the state, [see below](#the-fields-of-status) |
| `POST /settings` | Form fields `name`, `area`, `leds`, `supply`. `200` and a restart, or `400` and nothing changes |
| `POST /restart` | `200` and a restart |
| `POST /update` | Used by `tools/ota` |

All need the login (`ota_username`, `ota_password`) with HTTP basic authentication, and every `POST` also the header
`X-OTA-Update: 1`. Without them: `401` and `403`.

- **Always send all the fields.** A missing `area` is erased and a missing `leds` is rejected. A missing `supply` is kept.
- **Not while `on_trial` is true**: the restart would undo the update.
- **A new name changes the host name** after the restart: "Cocina 1" becomes `cocina-1.local`. Use names that give
  different host names. The MQTT topics don't change, since they use the MAC address.
- Home Assistant takes name and room only as suggestions. It keeps the entity ID of a light that already exists.

This script takes care of all of that, and keeps the login out of the command line. Run it from the root of the repo and
change only the first line (`name="..."`, `area="..."`, `leds=...`, one or several):

```bash
python3 -B - cocina-1.local leds=60 <<'EOF'
import http.client, sys, time, urllib.parse
from importlib.machinery import SourceFileLoader
from importlib.util import module_from_spec, spec_from_loader

loader = SourceFileLoader("ota", "tools/ota")
ota = module_from_spec(spec_from_loader("ota", loader))
loader.exec_module(ota)

host, changes = sys.argv[1], dict(a.split("=", 1) for a in sys.argv[2:])
if not changes or set(changes) - {"name", "area", "leds", "supply"}:
    sys.exit("ERROR: use name=, area=, leds= or supply=")
login = ota.read_login()
try:
    before = ota.get_status(host, login)
except ota.WrongLogin:
    sys.exit("ERROR: the lamp rejected the login")
if before["on_trial"]:
    sys.exit("ERROR: a new firmware is on trial. Try again in some seconds")
wanted = {key: str(before[key]) for key in ("name", "area", "leds", "supply")} | changes

connection = http.client.HTTPConnection(host, timeout=10)
connection.request("POST", "/settings", urllib.parse.urlencode(wanted), {
    "Authorization": login, "X-OTA-Update": "1", "Content-Type": "application/x-www-form-urlencoded"})
answer = connection.getresponse()
text = answer.read().decode()
if answer.status != 200:
    sys.exit(f"ERROR: {text}")

# The host name may have changed: look for the lamp at its IP address
time.sleep(3)
for _ in range(60):
    try:
        after = ota.get_status(before["ip"], login)
        if after["uptime"] < before["uptime"] or after["uptime"] < 60:
            break
    except (OSError, http.client.HTTPException, ValueError):
        pass
    time.sleep(1)
else:
    sys.exit("ERROR: the lamp did not come back")
if any(str(after[key]) != value.strip() for key, value in wanted.items()):
    sys.exit("ERROR: the lamp came back with other settings")
print(f"Saved. {after['name']} ({after['area'] or 'no room'}), {after['leds']} LEDs, {after['host']}.local")
EOF
```

### The fields of /status

| Field | Meaning |
|---|---|
| `name`, `area`, `leds`, `supply`, `host`, `id` | The settings, the host name without `.local`, and the `<id>` of the MQTT topics |
| `version` | Commit of the firmware. With `-dirty`, it had uncommitted changes |
| `build` | Checksum of the program: the only sure way to know which firmware it is |
| `on_trial` | New firmware, not confirmed yet |
| `rolled_back` | An installed firmware did not work, and this is the previous one |
| `mqtt` | Connected to the broker |
| `ip`, `rssi` | Address, and WiFi signal in dBm. Below -72 is weak |
| `uptime`, `reset_reason`, `free_memory` | Seconds since the start; why it started: `power on`, `restart`, `crash`, `blocked`, `low voltage`, `other`; free bytes |

It does not say whether the build is `lamp` or `lamp_usb`.

## 4. Change the firmware

### How a command becomes light

```
broker -> HomeAssistantHandler::on_message() -> apply_command()   changes LightState (what the user asked for)
                                             -> publish_state()   always answers with the real state
loop() -> sees a different LightState -> LED_controller.set_light() -> feed_light(), every 20 ms during a change
```

- `HomeAssistantProtocol.*`, `LightState.*` and `Slug.h` have no Arduino code. Put the logic there, so that it can be
  tested on the computer.
- `loop()` does everything: WiFi, web page, MQTT and LEDs. Nothing may wait in it: use `millis()`, not `delay()`.
- The LEDs work before the network. Nothing in `setup()` may wait for WiFi or the broker.

### Recipes

**Another field in the command or the state of the light**
1. Add it to `LightState`, also to its `operator==`: if it is missing there, `loop()` does not see the change.
2. Read it in `apply_command()`. Keep its principle: an invalid message changes nothing, a missing field keeps its value.
3. Write it in `state_message()`, and what Home Assistant needs to know in `discovery_message()`.
4. Use it in `LED_controller`.
5. Add tests in `test/test_light/test_light.cpp`, and update `home-assistant.md`.

**Another entity** (a sensor for the signal, a button, a number)
1. Give it its own discovery message: `homeassistant/<component>/lamp_<id>_<what>/config`, retained, with its own
   `unique_id`, the same `device.identifiers` and the same `availability_topic`. Home Assistant then shows it in the same
   device. Put its topics in `LampTopics`, under `lamp/<id>/`.
2. Publish it in `announce()`, which runs on every connection and when Home Assistant starts.
3. If it receives commands, subscribe in `connect()` and add the topic to `on_message()`. Read `payload` before
   publishing: both use the same buffer.
4. If it is sent periodically, use a timestamp, and not more often than needed.
5. Removing an entity later needs an empty retained message to its discovery topic: the broker remembers it.

**Effects in Home Assistant.** The code exists, but only the old master uses it. What is missing:
1. In the messages: `"effect": true` and `effect_list` in the discovery, and `effect` in the command and the state. Decide
   also what ends an effect (normally a new colour, or an effect called "None").
2. `LEDController::feed()` runs the effect of `m_mode`, with the values of `lamp_status`. Fill that structure and set the
   mode with `update_mode()`, and call `end_effect()` when changing. Set all the values: without the old master nobody
   initialises them.
3. Call either `feed()` or `feed_light()`, never both: `feed_light()` paints the whole strip again every second.
4. The effects ignore the brightness of `LightState`. They call `FastLED.show()`, which uses `FastLED.setBrightness()`.
5. They have only run with the old master. Look at each one on a lamp, also with few LEDs, before offering it.

Music modes are more work: the lamp has no audio of its own. The old master sent it the values over UDP.

**Another setting stored in the lamp.** Only for what differs between lamps; the rest goes in `config.h`.
1. `LampConfig`: a member, and reading and writing it in `load()` and `save()`. Its key has 15 characters at most.
   **Give it a default**: lamps that are already installed don't have it. Never rename or reuse existing keys.
2. `LampWebServer.cpp`: `save_settings()` and `send_status()`.
3. `LampWebPage.h`: the field in the form, and its name in the list of `render()`.
4. Here: the table of settings, and the script (two lists of keys).

**Another value in `/status`**: in `add_status()` of the `.ino`, or in `send_status()`. It has room for 1024 bytes: make
it larger if you add much.

### Limits that fail silently

| Limit | Where | If you exceed it |
|---|---|---|
| 1536 bytes per MQTT message, with its topic | `MQTT_BUFFER_SIZE` | It is not sent, or a received one is ignored. A test keeps the discovery below 1400 |
| Size of each `JsonDocument` | Where it is created | Fields disappear. Check `overflowed()` in a test |
| 1.9 MB of firmware | Partition table | The build fails. The table can only be changed over USB |
| 255 LEDs | 8-bit indexes | Endless loops |

Don't change these without a strong reason, since a mistake can lock everyone out: `handle_wifi()`, `FirmwareGuard`,
`/update`, the partitions and the versions of the libraries. If you must, test it on a lamp within reach of a USB cable.

### Test before touching a lamp

```bash
pio test -e native
pio run -e lamp
pio run -e lamp_legacy     # if you changed code that both use
```

Don't run two builds in the same folder at once: they delete each other's files. A worktree of your own avoids it.

To test messages without the live broker, `tools/test-broker start` runs one in Docker. It needs a lamp built with that
broker in `network_credentials.h`, so it needs the owner's yes as well.

```bash
tools/test-broker sub 'lamp/#'
tools/test-broker pub lamp/<id>/set '{"state":"ON","brightness":128}'
```

The integration in Home Assistant can be tested without a lamp and without firmware: publish the discovery, availability
and state of [home-assistant.md](home-assistant.md) to a test broker, with an invented `<id>`.

## 5. Release over WiFi

One command builds, uploads, restarts and checks. It asks nothing, and ends with 0 if the lamp runs the new firmware and
has confirmed it, or with 1 and the reason on stderr:

```bash
tools/ota cocina-1.local
```

A normal release takes about half a minute. One that is rolled back takes about 3 and a half, so **allow at least 6
minutes** and never kill it: it only stops the check, not the update.

### The complete sequence

1. **Finish the change**: tests pass and both builds work. If the owner asked you to commit, do it before the release:
   then `version` shows the exact commit. Otherwise it ends in `-dirty`.
2. **Look at the lamp**: `tools/ota <host> --status`. Continue only if `on_trial` is false and the signal is not weak.
   Write down `version`, `mqtt` and `rolled_back`.
3. **Know its power supply.** `tools/ota` installs the `lamp` build, at full brightness. A lamp powered by a USB port
   needs `--env lamp_usb`. The lamp can't tell you which one it is: if you don't know, ask.
4. **Check that you may release it alone** ([the table](#2-before-you-start)). If a test or a build fails, you may not.
5. **Save the light**, because the restart switches it on at full brightness. With Home Assistant, for example
   `scene.create` with `snapshot_entities`.
6. **Release** and look at the exit code.
7. **Check what `tools/ota` does not**: with `--status`, `mqtt` must be true again (give it some seconds). Then the new
   feature itself, through MQTT or Home Assistant.
8. **Restore the light** from step 5.
9. **Report** the version, what you tested and what only a person can see: colours, flicker, effects.

### Several lamps

One firmware is for all. Release to the lamp that is easiest to open, check it, and then install **the same file** in the
others, one after another, stopping at the first error:

```bash
set -e
tools/ota cocina-1.local
# check the first one completely, then:
for lamp in salon-1.local dormitorio-1.local; do
  tools/ota "$lamp" --file .pio/build/lamp/firmware.bin
done
```

### What protects the lamp, and what does not

A new firmware is on trial until it has been on the WiFi, with its web page running, for 10 seconds. If that does not
happen in 3 minutes, or it restarts before, the previous one comes back.

- **It does not check MQTT or the LEDs.** With a wrong broker, or a strip that stays dark, the firmware is confirmed. That
  is why step 7 exists.
- **There is no way back after the confirmation**, except another release. To install an old version, make a worktree of
  that commit, copy `network_credentials.h` into it and run its `tools/ota`. It must be a version with this update system.
- A power cut during the trial also brings the previous one back. Just release again.

### Changing the credentials

They are compiled into the firmware, so this is a release to every lamp.

- **Broker**: a mistake is not rolled back, but the lamp still works and can be updated. Check `mqtt`.
- **WiFi**: the lamp must find the new network within 3 minutes, or it goes back to the old one. Release just before the
  change, with the USB cable at hand. `tools/ota` can only check it if the computer can reach the lamp in the new network.
- **Login of the web page**: write the new one in the file and run `tools/ota` **in a terminal**: it asks for the login that
  the lamp has now, and checks the result with the new one. Without a terminal it stops before the upload, so an agent has
  to ask the owner to run it. Never ask for the password in the chat.

### When it fails

| Message | What happened | What to do |
|---|---|---|
| `does not answer at ...` | Nothing was installed | Try the IP address. Is it powered, was it renamed, are you in its network? |
| `rejected the login` | Nothing was installed: the file has another login than the lamp | Use the right `network_credentials.h`. Don't guess passwords |
| `the build failed` | Nothing was installed | `pio run -e lamp` shows the error |
| `already runs this firmware` | Not an error (exit code 0) | If you expected changes: was the right folder built? |
| `upload was interrupted`, `Update failed` | The lamp keeps its version | Check `--status` and try once more. Look at the signal |
| `the new firmware did not work` | It was rolled back | **Don't repeat it.** Find the cause: WiFi data, a crash in `setup()`, something that blocks |
| `did not come back` | Unknown | Wait 4 minutes and check `--status`, also with the IP address. Then tell the owner. Don't upload again blindly |

If a lamp is still lost after that, only the USB cable helps, and that is a job for the owner. The serial monitor
(`pio device monitor`) shows why it does not start.

- `firmware.bin` contains the passwords. Don't attach, upload or commit it.

## 6. Leave it finished

- Messages changed: update [home-assistant.md](home-assistant.md) in the same change. It is what the other repo trusts.
- Something in this guide changed (settings, `/status`, `tools/ota`): update it. New files: the table in AGENTS.md.
- Commit only when asked, on a branch. Your repo may have other rules (home-automation pushes every commit to its main
  branch): here, these apply.
- Changes in both repos: release a firmware that still understands the old messages first, then change Home Assistant.
- Tell the owner what was really tested: built, unit-tested, or seen on a real lamp.

## What has been proven

On one lamp with 38 LEDs, on 2026-12-22, with a test broker: commands and states over MQTT, reconnection to the broker,
eleven good releases over WiFi (27 to 29 s each, ten of them in a row), rejected uploads, the return to the previous firmware with a wrong WiFi and with a firmware
that freezes (about 3 min 20 s, reported correctly by `tools/ota`; `rolled_back` is false again after the next good release), changing the settings and the name
over HTTP, and the colours: red, green and blue are right, and the owner chose the default warm one (255, 147, 41) by eye.
At a very low brightness the colours are less exact, since each channel has only a few steps.

Power, on the same lamp: with a 1 A supply and no limit, the full warm light restarted it by low voltage, and the update was
undone. With the limit (`supply`) and a 2 A supply it ran without a restart at full white with constant WiFi traffic: for
20 s with `supply` 1000, and for 60 s with 2000. Not tested: `supply` 1000 with a real 1 A supply, and the very dim light
after a restart by low voltage.

Not yet: the live broker and Home Assistant, several lamps, changing the credentials over WiFi, the effects, and
`lamp_legacy` on a lamp. The settings script above was only run against a simulated lamp,
and before `supply` was added.
