#if !defined HOMEASSISTANTPROTOCOL_H
#define HOMEASSISTANTPROTOCOL_H

/* Messages of Home Assistant's MQTT light (JSON schema): https://www.home-assistant.io/integrations/light.mqtt/
 * No Arduino code here, so that it can be tested on the computer (pio test -e native) */
#include <stddef.h>
#include <stdint.h>
#include <string>
#include "LightState.h"

/* How this lamp presents itself */
struct LampIdentity
{
  std::string id; //Unique and constant, from the MAC address
  std::string name;
  std::string area; //Can be empty
  std::string host_name;
  std::string version;
};

struct LampTopics
{
  std::string discovery;
  std::string command;
  std::string state;
  std::string availability;

  explicit LampTopics(const std::string& id);
};

/* Apply a command to the light. Missing fields keep their value.
 * Returns false, without any change, if the message is not valid.
 * transition_ms is only changed if the command contains a transition */
bool apply_command(const char* payload, size_t length, LightState& light, uint32_t& transition_ms);

std::string state_message(const LightState& light);
std::string discovery_message(const LampIdentity& lamp);

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
