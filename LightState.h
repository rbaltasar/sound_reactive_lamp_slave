#if !defined LIGHTSTATE_H
#define LIGHTSTATE_H

/* No Arduino code here, so that it can be tested on the computer (pio test -e native) */
#include <stdint.h>
#include "config.h"

/* What the user asked for. The default is the light at power-up: warm, at middle brightness */
struct LightState
{
  bool on = true;
  uint8_t r = R_DEFAULT;
  uint8_t g = G_DEFAULT;
  uint8_t b = B_DEFAULT;
  uint8_t brightness = POWER_UP_BRIGHTNESS; //Kept while the lamp is off. Never 0

  bool operator==(const LightState& other) const
  {
    return on == other.on && r == other.r && g == other.g && b == other.b && brightness == other.brightness;
  }
  bool operator!=(const LightState& other) const { return !(*this == other); }
};

/* Convert the brightness selected by the user [0-255] into the output of the LEDs [0-255] */
uint8_t brightness_to_output(uint8_t brightness);

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
