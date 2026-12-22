#if !defined LEDCONTROLLER_H
#define LEDCONTROLLER_H

#if (ARDUINO >= 100)
 #include <Arduino.h>
#else
 #include <WProgram.h>
#endif

#include "config.h"
#include "LampConfig.h"
#include <FastLED.h>
#include "common_datatypes.h"
#include "LED_Static_Effects.h"
#include "LED_Music_Effects.h"
#include "timeSync.h"
#include "LightState.h"

class LEDStaticEffects;
class LEDMusicEffects;

class LEDController
{

private:

  CRGB m_leds[MAX_LEDS];
  lamp_status* m_lamp_status_request;
  uint8_t m_mode;
  timeSync* m_timer;

  LEDStaticEffects* m_static_effects;
  LEDMusicEffects* m_music_effects;

  /* Output of the LEDs, and the change to a new one */
  struct light_output
  {
    CRGB color;
    uint8_t level;
  };
  light_output m_output, m_fade_from, m_fade_to;
  bool m_fading;
  unsigned long m_fade_start, m_last_show;
  uint32_t m_fade_duration;

  void show_output();
  void ambient_light_effect();

public: 

  LEDController(lamp_status* lamp_status_request, timeSync* timer);
  ~LEDController();
  void setup(); 

  /* Normal lamp: change smoothly to the given light. The change is done by feed_light() */
  void set_light(const LightState& light, uint32_t transition_ms);
  void feed_light();

  void update_color();
  void update_brightness();
  void update_mode();

  void feed();
  void resync();

  void setRGB(RGBcolor color);
  void setRGB(uint8_t R, uint8_t G, uint8_t B);
  void setAllLeds(RGBcolor, unsigned long delay_ms);
  void setLeds(RGBcolor, unsigned long delay_ms,uint8_t count, bool erase_others = true);

  void end_effect();

};

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
