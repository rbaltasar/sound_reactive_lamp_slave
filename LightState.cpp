#include "LightState.h"
#include <math.h>

/* The eye is more sensitive to changes of dim light. This curve makes all the steps look similar */
static const float BRIGHTNESS_GAMMA = 2.2;
/* With less than this, the weakest channel of the warm color disappears and the color changes */
static const uint8_t MIN_OUTPUT = 3;

uint8_t brightness_to_output(uint8_t brightness)
{
  if(brightness == 0) return 0;
  uint8_t output = lroundf(255 * powf(brightness / 255.0f, BRIGHTNESS_GAMMA));
  return output > MIN_OUTPUT ? output : MIN_OUTPUT;
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
