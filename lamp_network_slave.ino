

#include "timeSync.h"
# include <WiFi.h>
#include "LED_controller.h"
#include "LampConfig.h"
#include "LampWebServer.h"
#include "FirmwareGuard.h"
#if defined LEGACY_MASTER
#include "MQTTHandler.h"
#include "UDPHandler.h"
#else
#include "HomeAssistantHandler.h"
#endif
#include "fw_version.h"
#include "network_credentials.h"

/* ------------------------ */
/* --- Global variables --- */
/* ------------------------ */

/* Web page with the settings and the software updates */
LampWebServer web_server;
/* Shared memory containing the global configuration and state of the lamp */
/* This object is shared within the LED Controller and the Communication Handler */
state_tracker<lamp_status> lamp_state;
/* Shared synchronized timer */
timeSync timer;
/* LED controller object */
LEDController LED_controller(&lamp_state.val,&timer);
#if defined LEGACY_MASTER
/* Polymorphic pointer. Shall point to the currently used communication class */
CommunicationHandler* communication_handler;
/* MQTT communication handler */
MQTTHandler mqtt_handler(&lamp_state.val,&timer);
/* UDP communication handler */
UDPHandler udp_handler(&lamp_state.val,&timer);
#else
/* Connection with Home Assistant */
HomeAssistantHandler home_assistant;
/* Light that the LEDs are showing, or changing to */
LightState shown_light;
#endif

/* WiFi connection state */
bool m_wifi_connected = false;
unsigned long m_last_wifi_attempt = 0;
/* Time of the last connection */
unsigned long m_wifi_connected_time = 0;
unsigned long m_last_iteration_debug = 0;

/* A new firmware is accepted after this time with a working connection */
#define FIRMWARE_CONFIRM_DELAY 10000

void setup()
{
  Serial.begin(115200);
  Serial.println("Lamp firmware " FW_VERSION);

  FirmwareGuard::begin();
  lamp_config.load();

  /* Setup the hardware */
  setup_hardware();

#if defined LEGACY_MASTER
  setup_legacy();
#else
  /* Be a lamp first: the light does not wait for any connection */
  shown_light = home_assistant.light();
  LED_controller.set_light(shown_light, DEFAULT_TRANSITION);
#endif

  /* Start the WiFi connection. It is established in the background */
  setup_wifi();

#if defined LEGACY_MASTER
  /* Start with MQTT communication. Create object */
  communication_handler = &mqtt_handler;
  mqtt_handler.set_broker(mqtt_server, mqtt_username, mqtt_password);
  communication_handler->configure();
  communication_handler->begin();
#else
  LampIdentity identity;
  identity.id = LampConfig::device_id().c_str();
  identity.name = lamp_config.name().c_str();
  identity.area = lamp_config.area().c_str();
  identity.host_name = lamp_config.host_name().c_str();
  identity.version = FW_VERSION;
  home_assistant.begin(identity, mqtt_server, mqtt_port, mqtt_username, mqtt_password);
#endif

  Serial.println("Finished setup");
}

#if defined LEGACY_MASTER
/* Initial configuration of the lamp when the system is booted */
void setup_legacy()
{
  lamp_state.val.lamp_mode = 99;
  lamp_state.val.color.R = 0;
  lamp_state.val.color.G = G_DEFAULT;
  lamp_state.val.color.B = 0;
  lamp_state.val.brightness = 1;
  lamp_state.val.effect_delay = 50;
  lamp_state.val.effect_speed = 50; 
  lamp_state.val.effect_amount = 1;
  lamp_state.val.sysState = STARTUP;

  /* Same configuration for the "old" variable. TODO: create copy operator */
  lamp_state.old.lamp_mode = 99;
  lamp_state.old.color.R = 0;
  lamp_state.old.color.G = G_DEFAULT;
  lamp_state.old.color.B = 0;
  lamp_state.old.brightness = 1;
  lamp_state.old.effect_delay = 50;
  lamp_state.old.effect_speed = 50; 
  lamp_state.old.effect_amount = 1;

  /* Init state */
  lamp_state.val.initState.isCompleted = false;
  lamp_state.val.initState.start_time = millis();

  /* Setup finished. Show leds */
  LED_controller.setLeds(lamp_state.val.color,0,num_leds()/3);
}
#endif

/* Get the IP address in String format */
String IpAddress2String(const IPAddress& ipAddress)
{
  return String(ipAddress[0]) + String(".") +\
  String(ipAddress[1]) + String(".") +\
  String(ipAddress[2]) + String(".") +\
  String(ipAddress[3])  ;
}

/* Start connecting to the WiFi network. Does not wait for the connection */
void setup_wifi()
{
  Serial.print("Connecting to ");
  Serial.print(ssid);
  Serial.println(" ...");

  /* The settings are in the firmware: do not write them into the flash memory each time */
  WiFi.persistent(false);
  WiFi.setHostname(lamp_config.host_name().c_str());
  WiFi.mode(WIFI_STA);
  /* The power saving mode causes delays and lost connections */
  WiFi.setSleep(false);
  WiFi.begin(ssid, password); // Connect to the network. Use network_credentials.h
  m_last_wifi_attempt = millis();

  /* Get MAC address */
  lamp_state.val.MACAddress_string = WiFi.macAddress();
  Serial.print("MAC address: ");
  Serial.println(lamp_state.val.MACAddress_string);
}

/* Detect changes in the WiFi connection and reconnect when necessary */
void handle_wifi()
{
  if(WiFi.status() == WL_CONNECTED)
  {
    if(!m_wifi_connected)
    {
      m_wifi_connected = true;
      m_wifi_connected_time = millis();

      /* Translate the IP address to String to have a unique name for MQTT client */
      lamp_state.val.IPAddress_string = IpAddress2String(WiFi.localIP());
      Serial.print("WiFi connection established! IP address: ");
      Serial.println(lamp_state.val.IPAddress_string);

      /* Only has an effect the first time */
      web_server.begin(lamp_config.host_name().c_str(), ota_username, ota_password, add_status);
    }
    /* The lamp can be updated again: a new firmware is good enough to keep it */
    if(web_server.is_started() && (millis() - m_wifi_connected_time) > FIRMWARE_CONFIRM_DELAY) FirmwareGuard::confirm();
    m_last_wifi_attempt = millis();
  }
  else
  {
    m_wifi_connected = false;

    /* The WiFi driver reconnects automatically. Start from scratch if it does not succeed */
    if((millis() - m_last_wifi_attempt) > WIFI_RECONNECT_INTERVAL)
    {
      Serial.println("No WiFi connection. Trying again");
      WiFi.disconnect();
      WiFi.begin(ssid, password);
      m_last_wifi_attempt = millis();
    }
  }
}

/* Setup the LED controller */
void setup_hardware()
{  
  LED_controller.setup();
  pinMode(LED_BUILTIN, OUTPUT);
}

/* Information for the web page */
void add_status(JsonDocument& status)
{
#if defined LEGACY_MASTER
  status["mode"] = lamp_state.val.lamp_mode;
  status["mqtt"] = lamp_state.val.initState.isCompleted;
#else
  status["mqtt"] = home_assistant.is_connected();
#endif
}

#if defined LEGACY_MASTER
/* Update the current lamp mode */
/* Switch between communication handlers when necessary */
void mode_update()
{
  Serial.print("Received change request to mode ");
  Serial.println(lamp_state.val.lamp_mode);

  /* Finish previous effect */
  LED_controller.end_effect();
  
  /* Switch communication handlers if necessary */
  if(lamp_state.val.lamp_mode >= 100 && lamp_state.old.lamp_mode < 100) //Switch from MQTT to UDP
  {
    /* Stop MQTT communication handler */
    communication_handler->stop();
    /* Assign UDP communication handler */
    communication_handler = &udp_handler;    
    /* Start UDP communication handler */
    communication_handler->begin();
  }
  else if(lamp_state.old.lamp_mode >= 100 && lamp_state.val.lamp_mode < 100) //Switch from UDP to MQTT
  {
    /* Stop UDP communication handler */
    communication_handler->stop();
    /* Assign MQTT communication handler */
    communication_handler = &mqtt_handler;
    /* Start MQTT communication handler */
    communication_handler->begin();
  } 

  /* ON request - force default colors */
  if(lamp_state.val.lamp_mode == 1)
  {
    Serial.println("ON request received");
    lamp_state.val.color.R = R_DEFAULT;
    lamp_state.val.color.G = G_DEFAULT;
    lamp_state.val.color.B = B_DEFAULT;     
  }
  
    
  /* Shadow current mode for evaluation of new requests */
  lamp_state.old.lamp_mode = lamp_state.val.lamp_mode; 
  
  /* Inform the LED controller about the update */
  LED_controller.update_mode();   
}

/* Check for update requests */
void status_update()
{   
  /* Check difference in mode request */
  if(lamp_state.val.lamp_mode != lamp_state.old.lamp_mode)
  {
    mode_update();
  }
  else
  {
    if((millis() - m_last_iteration_debug) > 2000)
    {
      Serial.println("No mode update request received:");
      Serial.print("Current mode: ");
      Serial.print(lamp_state.old.lamp_mode);
      Serial.print(" / Current request: ");
      Serial.println(lamp_state.val.lamp_mode);

      m_last_iteration_debug = millis();
    }
  }

  /* Check difference in light */
  if((lamp_state.val.light_amount != lamp_state.old.light_amount) && (lamp_state.val.lamp_mode == 4))
  {
    LED_controller.update_mode();
    lamp_state.old.light_amount = lamp_state.val.light_amount;
  }

  /* Check difference in brightness request */
  else if(lamp_state.val.brightness != lamp_state.old.brightness)
  {
    Serial.print("Received change request to brightness level ");
    Serial.println(lamp_state.val.brightness);    

    /* Shadow current change for evaluation of new requests */
    lamp_state.old.brightness = lamp_state.val.brightness;  
    
    /* Inform the LED controller about the update */
    LED_controller.update_mode();
  }

  /* Check difference in color request */
  else if(lamp_state.val.color.R != lamp_state.old.color.R || lamp_state.val.color.G != lamp_state.old.color.G || lamp_state.val.color.B != lamp_state.old.color.B)
  {
    //Serial.print("Received change request to color: ");
    //Serial.println(lamp_state.val.color.R);
    //Serial.println(lamp_state.val.color.G);   
    //Serial.println(lamp_state.val.color.B);  

    /* Shadow current change for evaluation of new requests */
    lamp_state.old.color.R = lamp_state.val.color.R;
    lamp_state.old.color.G = lamp_state.val.color.G;
    lamp_state.old.color.B = lamp_state.val.color.B;
    
    /* Inform the LED controller about the update */
    LED_controller.update_mode();
  }

  /* Check resync request */
  if(lamp_state.val.resync)
  {
    /* Resynchronize led controller */
    LED_controller.resync();

    /* Deactivate resync flag */
    lamp_state.val.resync = false;
  }
}

/* Wait for the initial communication handshake. The requests are sent by the MQTT communication handler */
void initComm()
{
  /* Check if answer was received. Go to normal mode, with the mode requested by the master */
  if(lamp_state.val.initState.isCompleted)
  {
    lamp_state.val.sysState = NORMAL;

    /* Give visual feedback */
    LED_controller.setAllLeds(lamp_state.val.color,0);      
  }
  /* Timeout. Switch on as a standalone lamp. The handshake continues in the background */
  else if( (millis() - lamp_state.val.initState.start_time) > lamp_state.val.initState.timeout )
  {
    Serial.println("No answer from the master. Working as a standalone lamp");
    lamp_state.val.lamp_mode = 1;
    lamp_state.val.sysState = NORMAL;
  }
}

#endif

/* Main loop */
void loop()
{
  /* Keep the WiFi connection */
  handle_wifi();

#if defined LEGACY_MASTER
  legacy_loop();
#else
  web_server.handle();
  home_assistant.network_loop();

  if(home_assistant.light() != shown_light)
  {
    shown_light = home_assistant.light();
    LED_controller.set_light(shown_light, home_assistant.transition_ms());
  }
  LED_controller.feed_light();
  delay(1); //Let the other tasks work
#endif

  if(web_server.is_restart_due())
  {
#if !defined LEGACY_MASTER
    home_assistant.stop();
#endif
    ESP.restart();
  }
}

#if defined LEGACY_MASTER
void legacy_loop()
{
  /* Execute the network loop of the currently used communication handler */
  communication_handler->network_loop();

  /* Do not lose the connection with the broker while UDP is being used */
  if(communication_handler != &mqtt_handler) mqtt_handler.keep_session();
  /* No updates during the music modes */
  else web_server.handle();

  switch(lamp_state.val.sysState)
  {
    case STARTUP:
      /* Handle initial communication handshake */
      initComm();
      break;
      
    case NORMAL: 
      /* Check for requested updates */
      status_update();
      /* Feed the LED controller */
      LED_controller.feed();   
      break;
  }
}
#endif
