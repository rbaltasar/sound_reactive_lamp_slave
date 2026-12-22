#include "HomeAssistantProtocol.h"
#include "Slug.h"
#include <ArduinoJson.h>
#include <string.h>

/* Longest accepted transition, in seconds */
static const float MAX_TRANSITION = 300;

LampTopics::LampTopics(const std::string& id):
discovery("homeassistant/light/lamp_" + id + "/config"),
command("lamp/" + id + "/set"),
state("lamp/" + id + "/state"),
availability("lamp/" + id + "/availability")
{

}

/* Read a value [0-255]. A missing one is valid and changes nothing */
static bool read_byte(JsonVariantConst value, uint8_t& target)
{
  if(value.isNull()) return true;
  /* Also fails if the number does not fit */
  if(!value.is<uint8_t>()) return false;
  target = value.as<uint8_t>();
  return true;
}

bool apply_command(const char* payload, size_t length, LightState& light, uint32_t& transition_ms)
{
  StaticJsonDocument<512> message;
  if(deserializeJson(message, payload, length) || !message.is<JsonObject>()) return false;

  /* Work on a copy, to apply everything or nothing */
  LightState result = light;

  JsonVariantConst state = message["state"];
  if(!state.isNull())
  {
    const char* text = state.as<const char*>();
    if(text == NULL) return false;
    if(strcmp(text, "ON") == 0) result.on = true;
    else if(strcmp(text, "OFF") == 0) result.on = false;
    else return false;
  }

  JsonVariantConst color = message["color"];
  if(!color.isNull())
  {
    if(!color.is<JsonObjectConst>()) return false;
    if(!read_byte(color["r"], result.r) || !read_byte(color["g"], result.g) || !read_byte(color["b"], result.b)) return false;
  }

  uint8_t brightness = result.brightness;
  if(!read_byte(message["brightness"], brightness)) return false;
  /* Brightness 0 means off. Remember the last visible one for the next time */
  if(brightness == 0) result.on = false;
  else result.brightness = brightness;

  JsonVariantConst transition = message["transition"];
  if(!transition.isNull())
  {
    if(!transition.is<float>()) return false;
    float seconds = transition.as<float>();
    if(!(seconds >= 0)) return false;
    transition_ms = (seconds > MAX_TRANSITION ? MAX_TRANSITION : seconds) * 1000;
  }

  light = result;
  return true;
}

std::string state_message(const LightState& light)
{
  StaticJsonDocument<256> message;
  message["state"] = light.on ? "ON" : "OFF";
  message["brightness"] = light.brightness;
  message["color_mode"] = "rgb";
  JsonObject color = message.createNestedObject("color");
  color["r"] = light.r;
  color["g"] = light.g;
  color["b"] = light.b;

  std::string text;
  serializeJson(message, text);
  return text;
}

std::string discovery_message(const LampIdentity& lamp)
{
  LampTopics topics(lamp.id);
  DynamicJsonDocument message(2048);

  message["name"] = nullptr; //The light is the main function of the device: use the name of the device
  message["unique_id"] = "lamp_" + lamp.id + "_light";
  message["default_entity_id"] = "light." + make_slug(lamp.name, '_');
  message["schema"] = "json";
  message["command_topic"] = topics.command;
  message["state_topic"] = topics.state;
  message["availability_topic"] = topics.availability;
  message["supported_color_modes"].add("rgb");
  message["brightness"] = true;
  message["flash"] = false;

  JsonObject device = message.createNestedObject("device");
  device["identifiers"].add("lamp_" + lamp.id);
  device["name"] = lamp.name;
  device["manufacturer"] = "rbaltasar";
  device["model"] = "Sound reactive lamp";
  device["sw_version"] = lamp.version;
  device["configuration_url"] = "http://" + lamp.host_name + ".local";
  if(!lamp.area.empty()) device["suggested_area"] = lamp.area;

  JsonObject origin = message.createNestedObject("origin");
  origin["name"] = "sound_reactive_lamp_slave";
  origin["sw_version"] = lamp.version;

  std::string text;
  serializeJson(message, text);
  return text;
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
