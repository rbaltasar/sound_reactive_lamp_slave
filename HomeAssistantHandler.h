#if !defined HOMEASSISTANTHANDLER_H
#define HOMEASSISTANTHANDLER_H

#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "HomeAssistantProtocol.h"

/* Offers the lamp to Home Assistant over MQTT, and keeps the connection with the broker */
class HomeAssistantHandler
{

private:

  WiFiClient m_wifi_client;
  PubSubClient m_client;

  const char* m_server;
  uint16_t m_port;
  const char* m_username;
  const char* m_password;

  LampIdentity m_lamp;
  LampTopics m_topics;
  LightState m_light;
  uint32_t m_transition_ms;
  unsigned long m_last_attempt;
  bool m_attempted;

  void connect();
  void announce();
  void publish_state();
  bool publish_retained(const std::string& topic, const std::string& message);
  void on_message(char* topic, byte* payload, unsigned int length);

public:

  HomeAssistantHandler();

  void begin(const LampIdentity& lamp, const char* server, uint16_t port, const char* username, const char* password);
  void network_loop();
  /* Say goodbye before a restart */
  void stop();

  bool is_connected() { return m_client.connected(); }
  /* Requested light, and how long the change to it takes */
  const LightState& light() const { return m_light; }
  uint32_t transition_ms() const { return m_transition_ms; }
};

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
