#if !defined LAMPCONFIG_H
#define LAMPCONFIG_H

#include <Arduino.h>
#include "config.h"

/* Maximum length of the texts, in bytes */
#define MAX_NAME_LENGTH 32

/* Settings of this lamp. They are stored in the flash memory (NVS) and survive software updates */
class LampConfig
{

private:

  String m_name;
  String m_area;
  uint8_t m_num_leds;
  uint16_t m_supply;

public:

  LampConfig();

  void load();
  /* Returns false, without any change, if a value is not valid. The changes apply after a restart */
  bool save(const String& name, const String& area, int num_leds, int supply);

  const String& name() const { return m_name; }
  /* Room suggested to Home Assistant. Can be empty */
  const String& area() const { return m_area; }
  uint8_t num_leds() const { return m_num_leds; }
  /* Current of the power supply, in mA */
  uint16_t supply() const { return m_supply; }
  /* Name of the lamp in the network, without ".local" */
  String host_name() const;
  /* Unique identifier: the MAC address, without separators */
  static String device_id();
};

extern LampConfig lamp_config;

/* Number of LEDs of this lamp */
inline uint8_t num_leds() { return lamp_config.num_leds(); }

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
