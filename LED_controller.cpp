
#include "LED_controller.h"

LEDController::LEDController(lamp_status* lamp_status_request, timeSync* timer):
m_lamp_status_request(lamp_status_request),
m_timer(timer),
m_output({CRGB(0, 0, 0), 0}),
m_fading(false),
m_fade_start(0),
m_last_show(0),
m_fade_duration(0)
{
  /* Create static effects object */
  m_static_effects = new LEDStaticEffects(this, m_leds, m_timer);
  /* Create music effects object */
  m_music_effects = new LEDMusicEffects(this, m_leds, m_timer);
}

LEDController::~LEDController()
{
  /* Deallocate memory */
  delete m_static_effects;
  delete m_music_effects;
}

/* Do timer resynchronization for static and music effects */
void LEDController::resync()
{
  m_static_effects->resync();
  m_music_effects->resync();
  
}

/* Hardware setup */
void LEDController::setup()
{
  /* Configure LED stripe */
  CLEDController& strip = FastLED.addLeds<WS2812, LED_PIN, GRB>(m_leds, MAX_LEDS);
  /* The dithering needs a continuous refresh. Without it, the colors would be wrong */
  FastLED.setDither(DISABLE_DITHER);

  /* Dim the strip when it would need more current than the power supply can give */
#if defined MAX_MILLIAMPS
  uint32_t limit = MAX_MILLIAMPS;
#else
  uint32_t limit = lamp_config.supply() - CONTROLLER_MILLIAMPS;
#endif
  /* Without this, a wrong value could restart the lamp forever */
  if(esp_reset_reason() == ESP_RST_BROWNOUT && limit > LOW_VOLTAGE_MILLIAMPS)
  {
    Serial.println("Restarted by low voltage: the light is limited until the next start");
    limit = LOW_VOLTAGE_MILLIAMPS;
  }
  FastLED.setMaxPowerInVoltsAndMilliamps(5, limit);
  
  /* Switch off the whole strip, also the LEDs that are not used */
  FastLED.clear(true);
  strip.setLeds(m_leds, num_leds());
}

/* Start a change to the given light, from whatever is visible now */
void LEDController::set_light(const LightState& light, uint32_t transition_ms)
{
  m_fade_from = m_output;
  m_fade_to.level = light.on ? brightness_to_output(light.brightness) : 0;
  /* Keep the color while switching off, and start with the right one when switching on */
  m_fade_to.color = light.on ? CRGB(light.r, light.g, light.b) : m_output.color;
  if(m_output.level == 0) m_fade_from.color = m_fade_to.color;

  m_fade_start = millis();
  m_fade_duration = transition_ms;
  m_fading = true;
}

/* Value between two others. The progress goes from 0 to 1 */
static uint8_t interpolate(uint8_t from, uint8_t to, float progress)
{
  return lroundf(from + ((float)to - from) * progress);
}

/* Do the next step of the change of the light, if it is already time for it */
void LEDController::feed_light()
{
  unsigned long now = millis();
  unsigned long since_last_show = now - m_last_show;

  if(!m_fading)
  {
    if(since_last_show >= LED_REFRESH_INTERVAL) show_output();
    return;
  }

  unsigned long elapsed = now - m_fade_start;
  if(elapsed >= m_fade_duration)
  {
    m_output = m_fade_to;
    m_fading = false;
  }
  else
  {
    if(since_last_show < FADE_STEP_INTERVAL) return;
    float progress = (float)elapsed / m_fade_duration;
    m_output.color.r = interpolate(m_fade_from.color.r, m_fade_to.color.r, progress);
    m_output.color.g = interpolate(m_fade_from.color.g, m_fade_to.color.g, progress);
    m_output.color.b = interpolate(m_fade_from.color.b, m_fade_to.color.b, progress);
    m_output.level = interpolate(m_fade_from.level, m_fade_to.level, progress);
  }
  show_output();
}

void LEDController::show_output()
{
  fill_solid(m_leds, num_leds(), m_output.color);
  FastLED.show(m_output.level);
  m_last_show = millis();
}

/* Set all leds with the same color */
void LEDController::setAllLeds(RGBcolor color, unsigned long delay_ms)
{
  setLeds(color,delay_ms,num_leds());
}

/* Set a defined number of LEDs with the same color, with or without erasing the non-set leds */
void LEDController::setLeds(RGBcolor color, unsigned long delay_ms, uint8_t count, bool erase_others)
{
  /* Clip value */
  color.R > 255 ? color.R = 255 : color.R = color.R;
  color.G > 255 ? color.G = 255 : color.G = color.G;
  color.B > 255 ? color.B = 255 : color.B = color.B;
  /* Set requested leds */
  for(uint8_t i = 0; i < count; i++ )
  {
    m_leds[i] = CRGB(color.R, color.G, color.B);
    /* Updating the strip takes some ms. Do it for each led only if a delay is requested */
    if(delay_ms > 0)
    {
      FastLED.show();
      delay(delay_ms); 
    }
  }
  /* Eras non-requested led */
  if(erase_others)
  {
    for(uint8_t i = count; i < num_leds(); i++ )
    {
      m_leds[i] = CRGB(0, 0, 0);
    }
  }
  FastLED.show();
}

/* Update the color for all leds */
void LEDController::update_color()
{
  setAllLeds(m_lamp_status_request->color,0);
} 

/* Update the LED stripe for static and dynamic effects */
void LEDController::feed()
{
  /* Ambient light effect */
  if(m_mode == 4) m_static_effects->feed_fade_to_color();
  /* Static effects - Range [10,99] */
  else if(m_mode >= 10 && m_mode < 99)
  {
    switch(m_mode - 10)
    {
      case RGB_LOOP:
        m_static_effects->RGBLoop();
        break;
      case FADE_IN_OUT:
        m_static_effects->FadeInOut(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B);
        break;
      case STROBE:
        m_static_effects->Strobe(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B,50, m_lamp_status_request->effect_speed, m_lamp_status_request->effect_delay);
        break;
      case FIRE:
        m_static_effects->Fire(55, 120,m_lamp_status_request->effect_speed);
        break;
      case HALLOWEEN_EYES:
        m_static_effects->HalloweenEyes(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, num_leds()/5, 2, true, 1, m_lamp_status_request->effect_speed,  m_lamp_status_request->effect_delay);
        break;         
      case CYCLON_BOUNCE:
        m_static_effects->CylonBounce(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, num_leds()/5, m_lamp_status_request->effect_speed, m_lamp_status_request->effect_delay);
        break;
      case TWINKLE:
        m_static_effects->Twinkle(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, 16, m_lamp_status_request->effect_speed, false);
        break;
      case TWINKLE_RANDOM:
        m_static_effects->TwinkleRandom(16, m_lamp_status_request->effect_speed, false);
        break;
      case SPARKLE:
        m_static_effects->Sparkle(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->effect_speed);
        break;
      case SNOW_SPARKLE:
        m_static_effects->SnowSparkle(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->effect_speed, m_lamp_status_request->effect_delay);
        break;
      case RUNNING_LIGHTS:
        m_static_effects->RunningLights(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->effect_speed);
        break;
      case COLOR_WIPE:
        m_static_effects->colorWipe(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->effect_speed);
         break;
      case RAINBOW_CYCLE:
         m_static_effects->rainbowCycle(m_lamp_status_request->effect_speed);
         break;
      case THEATER_CHASE:
         m_static_effects->theaterChase(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->effect_speed);
         break;
      case THEATER_CHASE_RAINBOW:
         m_static_effects->theaterChaseRainbow(m_lamp_status_request->effect_speed);
         break;
      case BOUNCING_COLORED_BALLS:
      {
         byte color[MAX_BOUNCING_BALLS][3] = { {m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B},
                                    {m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->color.R},
                                    {m_lamp_status_request->color.B, m_lamp_status_request->color.R, m_lamp_status_request->color.G},
                                    {m_lamp_status_request->color.R, m_lamp_status_request->color.R, m_lamp_status_request->color.G},
                                    {m_lamp_status_request->color.G, m_lamp_status_request->color.G, m_lamp_status_request->color.R},
                                    {m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.R},
                                    {m_lamp_status_request->color.B, m_lamp_status_request->color.B, m_lamp_status_request->color.G},
                                    {m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.R},
                                    {m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->color.G},
                                    {m_lamp_status_request->color.R, m_lamp_status_request->color.B, m_lamp_status_request->color.B}};
         m_static_effects->BouncingColoredBalls(m_lamp_status_request->effect_amount, color, true, 0);
         break;
      }
      case METEOR_RAIN:
      {
         int meteor_size = constrain((int)m_lamp_status_request->effect_amount, 1, num_leds() / 2);
         int trail_decay = constrain((int)m_lamp_status_request->effect_amount / 2, MIN_METEOR_TRAIL_DECAY, 255);
         m_static_effects->meteorRain(m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, meteor_size, trail_decay, true, m_lamp_status_request->effect_speed);
         break;
      }
      case FADE_TO_BLACK:
         m_static_effects->fadeAllToBlack(0x0F/*byte fadeValue*/, m_lamp_status_request->effect_speed);
         break;
      default:
        break;      
    }
  }
  /* Music effects - Range >= 100 */
  else if(m_mode >= 100)
  {
     switch(m_mode - 100)
    {
      case BUBBLE:
        m_music_effects->bubble_effect(m_lamp_status_request->effect_delay, m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->amplitude, m_lamp_status_request->effect_direction,m_lamp_status_request->new_payload);
        break;
      case ENERGY_BAR:
        m_music_effects->power_bars_effect(m_lamp_status_request->effect_delay, m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->amplitude, m_lamp_status_request->effect_direction, 0, 0);
        break;
      case ENERGY_BAR_COLOR:
        m_music_effects->power_bars_effect(m_lamp_status_request->effect_delay, m_lamp_status_request->color.R, m_lamp_status_request->color.G, m_lamp_status_request->color.B, m_lamp_status_request->amplitude, m_lamp_status_request->effect_direction, 1, m_lamp_status_request->color_increment);
        break;
    }
  }
}
  
/* Update the LED mode */
void LEDController::update_mode()
{
  /* Set local mode */
  m_mode = m_lamp_status_request->lamp_mode;

  /* Handle special cases (no effect) - Range[0,9] */
  switch(m_mode)
  {
    case 0: //Switch Off
      setAllLeds( (RGBcolor){0,0,0}, 0 );
      break;
    case 1: //Switch On (with brightness
    {
      /* The brightness is a divisor. Never divide by 0 */
      uint8_t divisor = m_lamp_status_request->brightness > 0 ? m_lamp_status_request->brightness : 1;
      RGBcolor color;
      color.R = m_lamp_status_request->color.R / divisor;
      color.G = m_lamp_status_request->color.G / divisor;
      color.B = m_lamp_status_request->color.B / divisor;
      setAllLeds(color, 0);
      break;
    }
    case 4: //Ambient light effect
      ambient_light_effect();
      break;    
  }
}

/* Cleanup and finish current effect */
void LEDController::end_effect()
{
  m_static_effects->end_effect();
  m_music_effects->end_effect();
}

/* Ambient light effect
*  The intensity of the light depends on the ambient light, provided by an external node
*/
void LEDController::ambient_light_effect()
{ 
  RGBcolor targetColor;
  /* Too much light. Shut down the lamp */
  if(m_lamp_status_request->light_amount > AMBIENT_LIGHT_THRESHOLD)
  {
    targetColor.R = 0;
    targetColor.G = 0;
    targetColor.B = 0;
  }
  /* Brightness depends on the light amount */
  else
  {
    float multiplier;

    if(m_lamp_status_request->light_amount > (AMBIENT_LIGHT_THRESHOLD / 2))
    {
      multiplier = (AMBIENT_LIGHT_THRESHOLD - m_lamp_status_request->light_amount) / (4*AMBIENT_LIGHT_THRESHOLD);
    }
    else if (m_lamp_status_request->light_amount > 0)
    {
      multiplier = (AMBIENT_LIGHT_THRESHOLD - m_lamp_status_request->light_amount) / (2*AMBIENT_LIGHT_THRESHOLD);
    }
    else
    {
      multiplier = 1;
    }

    targetColor.R = R_DEFAULT * multiplier;
    targetColor.G = G_DEFAULT * multiplier;
    targetColor.B = B_DEFAULT * multiplier;
  }

  /* Change smoothly to the target color */
  m_static_effects->start_fade_to_color(targetColor,AMBIENT_LIGHT_DELAY); 
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
