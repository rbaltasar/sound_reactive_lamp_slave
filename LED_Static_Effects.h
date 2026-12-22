
#if !defined LEDSTATICEFFECTS_H
#define LEDSTATICEFFECTS_H

#if (ARDUINO >= 100)
 #include <Arduino.h>
#else
 #include <WProgram.h>
#endif

#include "config.h"
#include <FastLED.h>
#include "LED_controller.h"
#include "timeSync.h"

class LEDController;

/* Maximum number of balls in the bouncing balls effect (one color defined for each) */
#define MAX_BOUNCING_BALLS 10
/* Minimum fading of the trail in the meteor rain effect. With lower values the trail fills the whole strip */
#define MIN_METEOR_TRAIL_DECAY 64

struct bouncing_mem_struct
{
  float* ImpactVelocity = NULL;
  float* TimeSinceLastBounce = NULL;
  int*   Position = NULL;
  long*  ClockTimeSinceLastBounce = NULL;
  float* Dampening = NULL;
  bool*  ballBouncing = NULL;
  float*   Height = NULL;
};

class LEDStaticEffects
{

private:

  LEDController* m_led_controller;
  CRGB* leds;
  timeSync* m_timer;
  bouncing_mem_struct m_bouncing_mem;
  /* State of the fade to a target color */
  RGBcolor m_fade_target, m_fade_increment;
  uint8_t m_fade_delay;
  bool m_fade_active;

  uint8_t fade_channel(uint8_t current, uint8_t target, uint8_t increment);

  int m_ball_count; //Number of balls the bouncing memory was allocated for

  int m_effect_state[3];
  bool start_sequence;
  unsigned long m_last_iteration;

  // Apply LED color changes
  void showStrip();
  // Set a LED color (not yet visible)
  void setPixel(int Pixel, byte red, byte green, byte blue);
  // Set all LEDs to a given color and apply it (visible)
  void setAll(byte red, byte green, byte blue);
  // Set all LEDs to a given color (not yet visible)
  void fillAll(byte red, byte green, byte blue);
  void setPixelHeatColor (int Pixel, byte temperature);

  byte * Wheel(byte WheelPos);

  bouncing_mem_struct* allocate_bouncing_mem(int BallCount);
  void deallocate_bouncing_mem();
  bouncing_mem_struct* get_bouncing_mem();

public:

  LEDStaticEffects(LEDController* led_controller, CRGB* leds_ptr, timeSync* timer);
  ~LEDStaticEffects();

  void end_effect();
  void resync();

  void start_fade_to_color(RGBcolor target_color, uint8_t delay_ms);
  void feed_fade_to_color();

  void RGBLoop();
  void FadeInOut(byte red, byte green, byte blue);
  void Strobe(byte red, byte green, byte blue, int StrobeCount, int FlashDelay, int EndPause);
  void Fire(int Cooling, int Sparking, int SpeedDelay);
  void HalloweenEyes(byte red, byte green, byte blue, int EyeWidth, int EyeSpace, bool Fade, int Steps, int FadeDelay, int EndPause);
  void CylonBounce(byte red, byte green, byte blue, int EyeSize, int SpeedDelay, int ReturnDelay);
  void Twinkle(byte red, byte green, byte blue, int Count, int SpeedDelay, bool OnlyOne);
  void TwinkleRandom(int Count, int SpeedDelay, bool OnlyOne);
  void Sparkle(byte red, byte green, byte blue, int SpeedDelay);
  void SnowSparkle(byte red, byte green, byte blue, int SparkleDelay, int SpeedDelay);
  void RunningLights(byte red, byte green, byte blue, int WaveDelay);
  void colorWipe(byte red, byte green, byte blue, int SpeedDelay);
  void rainbowCycle(int SpeedDelay);
  void theaterChase(byte red, byte green, byte blue, int SpeedDelay);
  void theaterChaseRainbow(int SpeedDelay);
  void BouncingColoredBalls(int BallCount, byte colors[][3], bool continuous, const uint8_t background);
  void meteorRain(byte red, byte green, byte blue, byte meteorSize, byte meteorTrailDecay, bool meteorRandomDecay, int SpeedDelay, bool dir = true);
  void fadeToBlack(int ledNo, byte fadeValue);
  void fadeAllToBlack(byte fadeValue, int SpeedDelay);

};

#endif

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
