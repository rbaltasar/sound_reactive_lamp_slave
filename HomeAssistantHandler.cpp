#include "HomeAssistantHandler.h"
#include "config.h"

/* Home Assistant announces its start here */
static const char* HA_STATUS_TOPIC = "homeassistant/status";
/* The discovery message does not fit in the default 256 bytes */
static const uint16_t MQTT_BUFFER_SIZE = 1536;

HomeAssistantHandler::HomeAssistantHandler():
m_client(m_wifi_client),
m_server(NULL),
m_port(1883),
m_username(NULL),
m_password(NULL),
m_topics(""),
m_transition_ms(DEFAULT_TRANSITION),
m_last_attempt(0),
m_attempted(false)
{

}

void HomeAssistantHandler::begin(const LampIdentity& lamp, const char* server, uint16_t port, const char* username, const char* password)
{
  m_lamp = lamp;
  m_topics = LampTopics(lamp.id);
  m_server = server;
  m_port = port;
  /* Without a user name, connect without login */
  m_username = strlen(username) > 0 ? username : NULL;
  m_password = m_username != NULL ? password : NULL;

  m_client.setServer(m_server, m_port);
  m_client.setBufferSize(MQTT_BUFFER_SIZE);
  m_client.setSocketTimeout(MQTT_ANSWER_TIMEOUT);
  m_client.setCallback([this](char* topic, byte* payload, unsigned int length) { on_message(topic, payload, length); });
}

void HomeAssistantHandler::network_loop()
{
  if(m_client.loop()) return;

  if(strlen(m_server) == 0 || WiFi.status() != WL_CONNECTED) return;
  if(m_attempted && (millis() - m_last_attempt) < MQTT_RECONNECT_INTERVAL) return;

  m_attempted = true;
  connect();
  m_last_attempt = millis();
}

/* Try once to connect to the broker */
void HomeAssistantHandler::connect()
{
  /* Open the connection here, since the MQTT client does not support short timeouts. It uses it if it is open */
  m_wifi_client.stop();
  if(!m_wifi_client.connect(m_server, m_port, MQTT_CONNECT_TIMEOUT))
  {
    Serial.println("MQTT broker not reachable");
    return;
  }

  /* If the lamp disappears, the broker publishes "offline" for it */
  std::string client_id = "lamp_" + m_lamp.id;
  if(!m_client.connect(client_id.c_str(), m_username, m_password, m_topics.availability.c_str(), 1, true, "offline"))
  {
    Serial.printf("MQTT connection failed, rc=%d\n", m_client.state());
    return;
  }

  Serial.println("Connected to the MQTT broker");
  m_client.subscribe(m_topics.command.c_str());
  m_client.subscribe(HA_STATUS_TOPIC);
  announce();
}

/* Tell Home Assistant everything about this lamp */
void HomeAssistantHandler::announce()
{
  if(!publish_retained(m_topics.discovery, discovery_message(m_lamp))) Serial.println("ERROR: discovery message not sent");
  publish_retained(m_topics.availability, "online");
  publish_state();
}

void HomeAssistantHandler::publish_state()
{
  publish_retained(m_topics.state, state_message(m_light));
}

bool HomeAssistantHandler::publish_retained(const std::string& topic, const std::string& message)
{
  return m_client.publish(topic.c_str(), message.c_str(), true);
}

/* The topic and the payload are in the buffer of the MQTT client: publishing overwrites them */
void HomeAssistantHandler::on_message(char* topic, byte* payload, unsigned int length)
{
  if(m_topics.command == topic)
  {
    uint32_t transition_ms = DEFAULT_TRANSITION;
    if(apply_command((const char*)payload, length, m_light, transition_ms)) m_transition_ms = transition_ms;
    else Serial.println("Invalid command ignored");
    /* Always answer, so that Home Assistant shows the real state */
    publish_state();
  }
  else if(strcmp(topic, HA_STATUS_TOPIC) == 0 && length == 6 && memcmp(payload, "online", 6) == 0)
  {
    announce();
  }
}

void HomeAssistantHandler::stop()
{
  if(!m_client.connected()) return;
  /* With a clean disconnection the broker does not do it for us */
  publish_retained(m_topics.availability, "offline");
  m_client.disconnect();
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
