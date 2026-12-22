
#if !defined CONFIG_H
#define CONFIG_H

//Hardware configuration
/* Size of the LED buffers. The number of LEDs of each lamp is set on its web page (see LampConfig.h) */
#define MAX_LEDS 255 //Not more: 8 bit LED indexes
#define MIN_LEDS 10 //Needed by some effects
#define DEFAULT_LEDS 38 //Until it is set. Normal lamp: 60 / Minilamp: 38 / Christmas: 50
/* Current of the power supply of the lamp, in mA. Also set on the web page */
#define DEFAULT_SUPPLY 1000
#define MIN_SUPPLY 500
#define MAX_SUPPLY 20000
/* Part of it for the ESP32, with the peaks of the WiFi. The strip gets the rest */
#define CONTROLLER_MILLIAMPS 400
/* Limit of the strip after a restart caused by low voltage: the supply cannot give what was expected */
#define LOW_VOLTAGE_MILLIAMPS 100
#define IR_PIN 8

#define NUM_MAX_LAMPS 6

#define LED_BUILTIN 2
# define LED_PIN 21
#define COLOR_MODE RGB //GRB

#define R_DEFAULT 255
#define G_DEFAULT 147
#define B_DEFAULT 41
/* Brightness when the lamp gets power [1-255] */
#if !defined POWER_UP_BRIGHTNESS
#define POWER_UP_BRIGHTNESS 255
#endif

/* Duration of a change of the light, unless Home Assistant asks for another one */
#define DEFAULT_TRANSITION 400
#define FADE_STEP_INTERVAL 20
/* Send the colors again from time to time, to repair LEDs disturbed by electrical noise */
#define LED_REFRESH_INTERVAL 1000

/* A new firmware must be reachable in this time. Otherwise the lamp goes back to the previous one */
#define FIRMWARE_CONFIRM_TIMEOUT 180000

/* Work as a standalone lamp if the master does not answer in this time after startup */
#define INIT_COMM_TIMEOUT 15000
#define ALIVE_PERIOD_MQTT 30000
#define ALIVE_PERIOD_UDP 5000

#define HANDSHAKE_ATTEMPT_INTERVAL 3000
#define WIFI_RECONNECT_INTERVAL 30000
#define MQTT_RECONNECT_INTERVAL 5000
/* Maximum time to wait for the broker. The LEDs are not updated meanwhile */
#define MQTT_CONNECT_TIMEOUT 500
/* Maximum time to wait for an answer of the broker, in seconds */
#define MQTT_ANSWER_TIMEOUT 2

#define AMBIENT_LIGHT_THRESHOLD 30.0
#define AMBIENT_LIGHT_DELAY 150

#define UDP_ALIVE_PORT 7002

//----------- Configuration -------------
//LED configuration
#define VAL_MAX_DB 20
#define RGB_MAX 255
#define RGB_MIN 0
#define Rout 20
#define Gin 12
#define Gout 24
#define Bin 20
#define Bout 32
#define SMOOTHNESS 5
#define MAX_LED_LENGTH 5
#define MAX_BASS_LENGTH 20
#define MAX_VOICE_LENGTH 20
#define BACKGROUND_MODE_3 0
#define BACKGROUND_MODE_1 10

//FFT configuration
#define NSAMPLES 64
#define THRESHOLD 1000
#define SAMPLING_FREQUENCY 200000

//---------- Debugging ------------------
#define DEBUG_UDP 1
//#define DEBUG_TRACES_TIME
//#define DEBUG_TRACES_FREQ
//#define DEBUG_TRACES_FREQ_SPECTRUM
//#define DEBUG_TRACES_RGB
//#define DEBUG_TRACES_LED
//#define DEBUG_TRACES_IR

#endif
