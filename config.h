
#if !defined CONFIG_H
#define CONFIG_H

//Hardware configuration
/* Each lamp has its own number of LEDs. Selected by the PlatformIO environment (see platformio.ini).
 * With the Arduino IDE, change the value here */
#if !defined NUM_LEDS
#define NUM_LEDS 100 //Normal lamp: 60 / Minilamp: 38 / Christmas: 50
#endif
#if NUM_LEDS > 255
#error "More than 255 LEDs are not supported (8 bit LED indexes)"
#endif
#define IR_PIN 8

#define NUM_MAX_LAMPS 6

#define LED_BUILTIN 2
# define LED_PIN 21
#define COLOR_MODE RGB //GRB

#define R_DEFAULT 255
#define G_DEFAULT 218
#define B_DEFAULT 107

/* Work as a standalone lamp if the master does not answer in this time after startup */
#define INIT_COMM_TIMEOUT 15000
#define ALIVE_PERIOD_MQTT 30000
#define ALIVE_PERIOD_UDP 5000

#define HANDSHAKE_ATTEMPT_INTERVAL 3000
#define WIFI_RECONNECT_INTERVAL 30000
#define MQTT_RECONNECT_INTERVAL 5000
/* Maximum time to wait for the broker. The LEDs are not updated meanwhile */
#define MQTT_CONNECT_TIMEOUT 500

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
