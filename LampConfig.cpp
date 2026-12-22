#include "LampConfig.h"
#include "Slug.h"
#include <Preferences.h>
#include <esp_mac.h>

static const char* NVS_NAMESPACE = "lamp";

LampConfig lamp_config;

LampConfig::LampConfig():
m_num_leds(DEFAULT_LEDS),
m_supply(DEFAULT_SUPPLY)
{

}

void LampConfig::load()
{
  Preferences preferences;
  /* It fails if nothing was stored yet: the default values are used */
  preferences.begin(NVS_NAMESPACE, true);
  m_name = preferences.getString("name", "");
  m_area = preferences.getString("area", "");
  int stored_leds = preferences.getUChar("leds", DEFAULT_LEDS);
  int stored_supply = preferences.getUShort("supply", DEFAULT_SUPPLY);
  preferences.end();

  m_supply = constrain(stored_supply, MIN_SUPPLY, MAX_SUPPLY);
  m_num_leds = constrain(stored_leds, MIN_LEDS, MAX_LEDS);
  if(m_name.isEmpty()) m_name = "Lamp " + device_id().substring(8);
}

bool LampConfig::save(const String& name, const String& area, int num_leds, int supply)
{
  if(name.isEmpty() || name.length() > MAX_NAME_LENGTH || area.length() > MAX_NAME_LENGTH) return false;
  if(num_leds < MIN_LEDS || num_leds > MAX_LEDS) return false;
  if(supply < MIN_SUPPLY || supply > MAX_SUPPLY) return false;

  Preferences preferences;
  if(!preferences.begin(NVS_NAMESPACE, false)) return false;
  bool stored = preferences.putString("name", name) > 0;
  /* An empty text also returns 0 */
  stored = (preferences.putString("area", area) > 0 || area.isEmpty()) && stored;
  stored = preferences.putUChar("leds", num_leds) > 0 && stored;
  stored = preferences.putUShort("supply", supply) > 0 && stored;
  preferences.end();
  return stored;
}

String LampConfig::host_name() const
{
  return String(make_slug(m_name.c_str(), '-').c_str());
}

String LampConfig::device_id()
{
  uint8_t mac[6];
  esp_read_mac(mac, ESP_MAC_WIFI_STA);
  char id[13];
  snprintf(id, sizeof(id), "%02x%02x%02x%02x%02x%02x", mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  return String(id);
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
