
#include "MQTTHandler.h"

/* Constructor. The object is created ony once */
MQTTHandler::MQTTHandler(lamp_status* lamp_status_request,timeSync* timer):
CommunicationHandler(lamp_status_request,MQTT,timer),
//jsonBuffer(250),
m_last_reconnect_attempt(0),
m_last_handshake_attempt(0),
m_last_alive_tx(0),
m_last_alive_rx(0)
{
  
}

/* Set the address of the broker and the login. An empty user name means no login */
void MQTTHandler::set_broker(const char* server, const char* username, const char* password)
{
  m_server = server;
  m_username = strlen(username) > 0 ? username : NULL;
  m_password = m_username != NULL ? password : NULL;
}

/* Start communication */
void MQTTHandler::configure() 
{
  /* Set client */
  m_client.setClient(espClient);
  /* Define MQTT broker */
  m_client.setServer(m_server, 1883);
  /* Define callback function */
  m_client.setCallback(std::bind(&MQTTHandler::callback, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3));

}

/* Start communication */
void MQTTHandler::begin() 
{
  /* Force an immediate connection attempt (if needed) in the network loop */
  m_last_reconnect_attempt = millis() - MQTT_RECONNECT_INTERVAL - 1;

  /* Reset alive timer to avoid detecting a communication error */
  m_last_alive_rx = millis();

  /* Force a alive tx timeout to send inmediately an alive message */
  m_last_alive_tx = millis() - ALIVE_PERIOD_MQTT - 1;
}

/* Stop communication. TODO: unsubscribe? */
void MQTTHandler::stop()
{
  //Nothing to do. The connection is kept open: see keep_session()
  Serial.println("Stopping MQTT communication handler");
  //unsubscribe_topics();
  //delay(100);
  //m_client.disconnect();
}

/* Configure the callback function for a subscribed MQTT topic */
void MQTTHandler::callback(char* topic, byte* payload, unsigned int length) {

  /* Print message (debugging only) */
  Serial.print("Message arrived [");
  Serial.print(topic);
  Serial.print("] ");
  for (int i = 0; i < length; i++) {
    Serial.print((char)payload[i]);
  }
  Serial.println();
  Serial.print("With length: ");
  Serial.println(length);

  /* Alive check topic. Handled before parsing, since only the arrival of the message matters */
  if(strcmp(topic,"lamp_network/alive_rx") == 0)
  {
    /* Update last alive check received to keep communication alive */
    m_last_alive_rx = millis();
    return;
  }

  /* Parse JSON object. The payload is not null-terminated: the length is needed */
  StaticJsonDocument<256> root;
  DeserializationError error = deserializeJson(root, payload, length);

  /* Test if parsing succeeded */
  if (error) {
    Serial.print("deserializeJson() failed: ");
    Serial.println(error.c_str());
    return;
  }

  /* Filter for topics */
  /* Mode request */
  if( strcmp(topic,"lamp_network/mode_request") == 0 )
  {

    Serial.print("Lamp mode requested: ");
    Serial.println(m_lamp_status_request->lamp_mode);
    
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID))
    {
      Serial.print("Message not addressed to this device: ");
      Serial.print((uint8_t)root["id_mask"]);
      Serial.print(" / ");
      Serial.println(m_lamp_status_request->deviceID);
      return;
    }
    
    /* Update shared memory */
    Serial.print("Updating requested mode to: ");
    Serial.println((int)root["mode"]);
    m_lamp_status_request->lamp_mode = root["mode"];
    
  }
  /* Brightness request */
  else if(strcmp(topic,"lamp_network/light_intensity") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;
    
    int rcv = root["intensity"];
    
    /* Value conversion: the brightness is used as a divisor, from 1 (brightest) to 10. 
     * Must never be 0. TODO: improve */
    if(rcv == 0) rcv = 255;    
    else rcv = 11 - constrain(rcv, 1, 10);    
    
    /* Update shared memory */
    m_lamp_status_request->brightness = rcv;
    Serial.print("Brightness requested: ");
    Serial.println(rcv);
  }
  /* Brightness decrease */
  else if(strcmp(topic,"lamp_network/light_intensity_increase") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;  
    
    /* Update shared memory. 1 is the brightest level (used as a divisor) */
    if(m_lamp_status_request->brightness > 1){
      m_lamp_status_request->brightness--;
    }
    Serial.print("Brightness requested: ");
    Serial.println(m_lamp_status_request->brightness);
  }
  /* Brightness increase */
  else if(strcmp(topic,"lamp_network/light_intensity_decrease") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;  
    
    /* Update shared memory */
    if(m_lamp_status_request->brightness < 10){
      m_lamp_status_request->brightness++;
    }
    Serial.print("Brightness requested: ");
    Serial.println(m_lamp_status_request->brightness);
  }
  /* Effect delay request */
  else if(strcmp(topic,"lamp_network/effect_delay") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;
    
    int rcv = root["delay"];
    /* Update shared memory */
    m_lamp_status_request->effect_amount = rcv;    
    m_lamp_status_request->effect_delay = rcv * 10; //Delay in ms. TODO: improve conversion
    Serial.print("Delay requested: ");
    Serial.println(rcv);
  }
  
  /* Effect speed request */
  else if(strcmp(topic,"lamp_network/effect_speed") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;
    
    /* Value conversion. TODO: improve */
    int rcv = root["speed"];
    rcv = 1000 - 10 * constrain(rcv, 0, 100); //Must not be negative
    /* Update shared memory */
    m_lamp_status_request->effect_speed = rcv; //Delay in ms
    Serial.print("Effect speed requested: ");
    Serial.println(rcv);
  }  

  /* Light color request */
  else if(strcmp(topic,"lamp_network/light_color") == 0)
  {
    /* Check if this message is targeted for this node */
    if(!is_targeted_device((uint8_t)root["id_mask"],m_lamp_status_request->deviceID)) return;
    
    /* Update shared memory */
    m_lamp_status_request->color.R = root["R"];
    m_lamp_status_request->color.G = root["G"];
    m_lamp_status_request->color.B = root["B"];

    // Output to serial monitor
    Serial.print("Color requested: ");
    Serial.println(m_lamp_status_request->color.R);
    Serial.println(m_lamp_status_request->color.G);
    Serial.println(m_lamp_status_request->color.B);
  }
  
  /* Light amount information */
  else if(strcmp(topic,"livingroom_node/light") == 0)
  {
    /* Update shared memory */
    m_lamp_status_request->light_amount = root["light"];
    Serial.print("Received light amount: ");
    Serial.println(m_lamp_status_request->light_amount);
  }

  /* Initial communication handshake response */
  else if(strcmp(topic,"lamp_network/initcommrx") == 0)
  {
    /* Check if the handshake is addressed to this node. Before ID assignation the MAC address is the unique identifier */
    const char* mac_request = root["mac"];
    if(mac_request != NULL && strcmp(mac_request,m_lamp_status_request->MACAddress_string.c_str()) == 0 && !root["id"].isNull())
    {
      /* Update shared memory */
      m_lamp_status_request->deviceID = root["id"];
      m_lamp_status_request->hasDeviceID = true;
      m_lamp_status_request->lamp_mode = root["mode"];      
      m_lamp_status_request->initState.isCompleted = true;

      /* The master is alive */
      m_last_alive_rx = millis();

      Serial.print("Successfull communication setup. Device ID: ");
      Serial.println(m_lamp_status_request->deviceID);
    }     
  }
}

/* Communication handling loop. Never blocks for long, so that the lamp also works without broker or master */
void MQTTHandler::network_loop()
{
  /* MQTT loop */
  m_client.loop();
  delay(10);

  unsigned long now = millis(); 

  /* Detect the loss of the master (no alive message received in defined time).
   * The lamp keeps working in the current mode. Start a new handshake, in case the master was restarted */
  if( m_lamp_status_request->initState.isCompleted && ((now - m_last_alive_rx) > (3*ALIVE_PERIOD_MQTT)) )
  {   
    Serial.println("Lost communication with the master. Starting a new handshake");
    m_lamp_status_request->initState.isCompleted = false;
  }

  /* Reconnect in case of issue */
  if (!m_client.connected())
  {
    if( (now - m_last_reconnect_attempt) <= MQTT_RECONNECT_INTERVAL ) return;
    reconnect();
    m_last_reconnect_attempt = millis();
    if (!m_client.connected()) return;
  }

  /* Request an ID to the master */
  if( !m_lamp_status_request->initState.isCompleted && ((now - m_last_handshake_attempt) > HANDSHAKE_ATTEMPT_INTERVAL) )
  {
    publish_initcomm();
    m_last_handshake_attempt = now;
  }

  /* Publish alive message. Without an ID, this lamp would be mistaken for another one */
  if( m_lamp_status_request->hasDeviceID && ((now - m_last_alive_tx) > ALIVE_PERIOD_MQTT) )
  { 
    Serial.println("Publishing alive TX (MQTT)");
    m_client.publish("lamp_network/alive_tx", String(m_lamp_status_request->deviceID).c_str());
    m_last_alive_tx = now;
  }
}

/* Keep the connection with the broker open while another communication handler is being used.
 * A lost connection is not recovered here, since connecting would interrupt the music effects */
void MQTTHandler::keep_session()
{
  if (m_client.connected()) m_client.loop();
}

/* Subscribe to all the topics from the topic list */
void MQTTHandler::subscribe_topics()
{
  /* Subscribe to topics */
  Serial.println("Subscribing to topics");

  bool retval;

  for(uint8_t i = 0; i < NUM_SUBSCRIBED_TOPICS; i++)
  {
    retval = m_client.subscribe(topic_subscribe_list[i].c_str());
    Serial.print("Subscribed to topic: ");
    Serial.print(topic_subscribe_list[i].c_str());
    Serial.print(" with result: ");
    Serial.println(retval);
    delay(10);
  }
}

/* Unubscribe to all the topics from the topic list */
void MQTTHandler::unsubscribe_topics()
{
  /* Subscribe to topics */
  Serial.println("Unubscribing to topics");

  for(uint8_t i = 0; i < NUM_SUBSCRIBED_TOPICS; i++)
  {
    m_client.unsubscribe(topic_subscribe_list[i].c_str());
  }
}


/* Check if the broker accepts connections. The MQTT client itself does not support short timeouts */
bool MQTTHandler::is_broker_reachable()
{
  WiFiClient probe;
  bool reachable = probe.connect(m_server, 1883, MQTT_CONNECT_TIMEOUT);
  probe.stop();
  return reachable;
}

/* Try once to reconnect to the MQTT broker */
void MQTTHandler::reconnect()
{
  /* The WiFi connection is handled in the main loop */
  if (WiFi.status() != WL_CONNECTED) return;

  Serial.print("Attempting MQTT connection...");

  if (!is_broker_reachable())
  {
    Serial.println("broker not reachable");
    return;
  }

  // Attempt to connect
  if (m_client.connect(m_lamp_status_request->IPAddress_string.c_str(), m_username, m_password)) //Unique name for each instance of a slave
  {
    Serial.println("connected");

    m_client.publish("lamp_network/connected",m_lamp_status_request->IPAddress_string.c_str()); //This is always published
    //Resubscribe
    subscribe_topics();
  }
  else
  {
    Serial.print("failed, rc=");
    Serial.println(m_client.state());
  }
}

/* Publish initial communication handshake */
void MQTTHandler::publish_initcomm()
{

  Serial.println("Starting communication handshake");
  StaticJsonDocument<128> root_send;
  
  /* Send information about our MAC address, IP and reset reason */
  root_send["mac"] = m_lamp_status_request->MACAddress_string.c_str();
  root_send["ip"] = m_lamp_status_request->IPAddress_string.c_str();
  root_send["rst_0"] = "0";
  root_send["rst_1"] = "0";

  char JSONmessageBuffer[128];
  serializeJson(root_send, JSONmessageBuffer);

  auto pubSuccess = m_client.publish("lamp_network/initcomm_tx",JSONmessageBuffer);

  Serial.print("Publish result: ");
  Serial.println(pubSuccess);
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
