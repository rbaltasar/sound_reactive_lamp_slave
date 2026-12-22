#include "UDPHandler.h" 

UDPHandler::UDPHandler(lamp_status* lamp_status_request,timeSync* timer):
CommunicationHandler(lamp_status_request,UDP,timer),
m_rx_queue(NULL),
m_received_mode_select(false),
m_received_config(false),
m_received_color_payload(false),
m_last_alive_tx(0),
m_last_alive_rx(0)
{
 
}

UDPHandler::~UDPHandler()
{

}

UDP_Message_Id UDPHandler::get_msg_id(uint8_t msgID)
{
  if(msgID == 0) return MODE_SELECT;
  else if(msgID == 1) return SYNC_REQ;
  else if(msgID == 2) return ACK;
  else if(msgID == 4) return PAYLOAD_SINGLE;
  else if(msgID == 5) return PAYLOAD_WINDOW;
  else if(msgID == 6) return PAYLOAD_FULL;
  else if(msgID == 7) return CONFIGURATION;
  
  else return ERR;  
}

void UDPHandler::begin() 
{
  Serial.println("Starting UDP communication handler");
 
  /* Discard messages from a previous session */
  if(m_rx_queue == NULL) m_rx_queue = xQueueCreate(UDP_QUEUE_LENGTH, sizeof(udp_rx_message));
  else xQueueReset(m_rx_queue);

  m_received_mode_select = false;
  m_received_color_payload = false;
  m_received_config = false;
  m_lamp_status_request_local.resync = false;

  /* Avoid timeout when starting UDP communication */
  m_last_alive_rx = millis();

  /* Default effect delay */
  m_lamp_status_request->effect_delay = 30;

  if(m_rx_queue != NULL && m_UDP.listenMulticast(IPAddress(239,1,2,3), 7001))
  {
    m_UDP.onPacket([this](AsyncUDPPacket packet) { on_packet(packet); });
  }
  else Serial.println("Error starting UDP communication");
}

/* Called from the UDP task. Only hands over the message to the main loop */
void UDPHandler::on_packet(AsyncUDPPacket& packet)
{
  udp_rx_message message;

  /* Discard empty packets and packets that do not fit into the message buffer */
  if(packet.length() == 0 || packet.length() > sizeof(message.data)) return;

  message.remote_ip = (uint32_t)packet.remoteIP();
  message.length = packet.length();
  memcpy(message.data, packet.data(), packet.length());

  /* Do not wait if the queue is full: the message is lost */
  xQueueSend(m_rx_queue, &message, 0);
}

/* Convert a relative amplitude in an interval [0-100] to an absolute amplitude
 * proportional to the number of leds. Values above 100 are clipped, so that
 * the result never exceeds the number of leds
 * Todo: Non UDP-relevant, move to music effects
 */
uint8_t UDPHandler::compute_amplitude(uint8_t relative_amplitude)
{
  if(relative_amplitude > 100) relative_amplitude = 100;

  float amplitude = (float)relative_amplitude / 100.0;

  amplitude *= num_leds();

  return (uint8_t)amplitude;
}

/* Minimum number of bytes needed to interpret a message of the given type */
size_t UDPHandler::get_min_msg_length(UDP_Message_Id msg_id)
{
  switch(msg_id)
  {
    case MODE_SELECT: return sizeof(udp_mode_select);
    case SYNC_REQ: return sizeof(udp_sync_req);
    case CONFIGURATION: return sizeof(udp_music_mode_configuration);
    case PAYLOAD_SINGLE: return sizeof(udp_payload_msg);
    case PAYLOAD_WINDOW: return offsetof(udp_payload_window_spectrum_msg, payload); //Payload elements are checked separately
    default: return 1;
  }
}

void UDPHandler::process_message(const uint8_t* data, size_t length)
{
  UDP_Message_Id msg_id = get_msg_id(data[0]);

  /* Discard truncated messages */
  if(length < get_min_msg_length(msg_id))
  {
    Serial.println("Truncated UDP message discarded");
    return;
  }

  switch(msg_id)
  {
    case MODE_SELECT:
    {
      
      udp_mode_select msg_struct;
      memcpy(&msg_struct, data, sizeof(msg_struct));

      m_lamp_status_request_local.lamp_mode = msg_struct.mode_select;

      m_received_mode_select = true;
      
      Serial.print("Received Mode Select: ");
      Serial.println(msg_struct.mode_select);
        
      break;
    }
    case SYNC_REQ:
    {
      udp_sync_req msg_struct;
      memcpy(&msg_struct, data, sizeof(msg_struct));

      m_lamp_status_request_local.resync = true;

      Serial.print("Received Sync Request: ");
      Serial.println(msg_struct.delay_ms);
 
        
      break;
    }
    case CONFIGURATION:
    {
      
      udp_music_mode_configuration msg_struct;
      memcpy(&msg_struct, data, sizeof(msg_struct));

      m_lamp_status_request_local.effect_delay = msg_struct.effect_delay;
      m_lamp_status_request_local.effect_direction = msg_struct.effect_direction;
      m_lamp_status_request_local.color.R = msg_struct.base_color.R;
      m_lamp_status_request_local.color.G = msg_struct.base_color.G;
      m_lamp_status_request_local.color.B = msg_struct.base_color.B;
      m_lamp_status_request_local.color_increment = msg_struct.color_increment;
      
      m_received_config = true;
      
      Serial.print("Received configuration message: ");
      Serial.println(msg_struct.effect_delay);
      Serial.println(msg_struct.effect_direction);
      Serial.println(msg_struct.base_color.R);
      Serial.println(msg_struct.base_color.G);
      Serial.println(msg_struct.base_color.B);
      Serial.println(msg_struct.color_increment);
        
      break;
    }
    case PAYLOAD_SINGLE:
    {
      udp_payload_msg msg_struct;
      memcpy(&msg_struct, data, sizeof(msg_struct));

      /* Check if this message is targeted for this node */
      if(!is_targeted_device(msg_struct.payload.mask,m_lamp_status_request->deviceID))
      {
        /* With single payload, a message not addressed to this node is discarded
         * The effect must be zero
         */
        /* In ENERGY BAR COLOR the color is the configured base color, which must be kept */
        if(m_lamp_status_request->lamp_mode != (100 + ENERGY_BAR_COLOR))
        {
          m_lamp_status_request_local.color.R = 0;
          m_lamp_status_request_local.color.G = 0;
          m_lamp_status_request_local.color.B = 0;
        }
        m_lamp_status_request_local.amplitude = 0;
      }
      else
      {
        /* Do not update the color if the selected effect is ENERGY BAR COLOR */
        if(m_lamp_status_request->lamp_mode != (100 + ENERGY_BAR_COLOR))
        {
          m_lamp_status_request_local.color.R = msg_struct.payload.color.R;
          m_lamp_status_request_local.color.G = msg_struct.payload.color.G;
          m_lamp_status_request_local.color.B = msg_struct.payload.color.B;
        }
        
        m_lamp_status_request_local.amplitude = compute_amplitude(msg_struct.payload.amplitude);
      }

#if 0
      Serial.print("Received Single Payload msg: [");
      Serial.print(msg_struct.payload.color.R);
      Serial.print("][");
      Serial.print(msg_struct.payload.color.G);
      Serial.print("][");
      Serial.print(msg_struct.payload.color.B);
      Serial.print("][");
      Serial.print(msg_struct.payload.amplitude);
      Serial.println("]");
#endif

      m_received_color_payload = true;
        
      break;
    }
    case PAYLOAD_WINDOW:
    {
      udp_payload_window_spectrum_msg msg_struct;
      memcpy(&msg_struct, data, length < sizeof(msg_struct) ? length : sizeof(msg_struct));

      Serial.println("Received Window Payload msg:");
      Serial.print("Size: ");
      Serial.println(msg_struct.numMsg);

      /* Discard messages announcing more elements than supported or received */
      if(msg_struct.numMsg > NUM_MAX_LAMPS ||
         length < offsetof(udp_payload_window_spectrum_msg, payload) + msg_struct.numMsg * sizeof(udp_payload))
      {
        Serial.println("Invalid window payload size. Message discarded");
        break;
      }

      /* Loop over all received frequency windows */
      for(uint8_t i=0; i < msg_struct.numMsg; i++)
      {        
        /* Filter the message addressed to this node */
        if(is_targeted_device(msg_struct.payload[i].mask,m_lamp_status_request->deviceID))
        {
          Serial.print("Message addressed to this node: ");
          Serial.print("R: ");
          Serial.print(msg_struct.payload[i].color.R);
          Serial.print(" G: ");
          Serial.print(msg_struct.payload[i].color.G);
          Serial.print(" B: ");
          Serial.print(msg_struct.payload[i].color.B);
          Serial.print(" Ampl: ");
          Serial.print(msg_struct.payload[i].amplitude);
          Serial.print(" Mask: ");
          Serial.println(msg_struct.payload[i].mask);

          /* Do not update the color if the selected effect is ENERGY BAR COLOR */
          if(m_lamp_status_request->lamp_mode != (100 + ENERGY_BAR_COLOR))
          {
            m_lamp_status_request_local.color.R = msg_struct.payload[i].color.R;
            m_lamp_status_request_local.color.G = msg_struct.payload[i].color.G;
            m_lamp_status_request_local.color.B = msg_struct.payload[i].color.B;
          }
          
          m_lamp_status_request_local.amplitude = compute_amplitude(msg_struct.payload[i].amplitude);

          m_received_color_payload = true;

          /* Do not continue searching */
          break;          
        }        
      }      
        
      break;
    }
    case PAYLOAD_FULL:
    {
      /* Not supported yet */
      Serial.print("Received Full Payload msg: [");
      Serial.println("]");
        
      break;
    }
    case ACK:
    default:
      break;                 
  }

}

void UDPHandler::stop()
{
  Serial.println("Stopping UDP communication handler");
  m_UDP.close();
}

void UDPHandler::synchronize(unsigned long delay_ms)
{ 
  Serial.print("Synchronized with delay: ");
  Serial.println(delay_ms);

  /* Delay synchronization */
  delay(delay_ms);
}

void UDPHandler::send_alive()
{

  Serial.println("Sending UDP alive");
  
  uint8_t nodeId = m_lamp_status_request->deviceID;

  if((uint32_t)m_master_ip != 0)
  {
    m_UDP.writeTo(&nodeId, sizeof(nodeId), m_master_ip, 7002);
  }
  
}

/* Make the content of the last processed message available for the rest of the system */
void UDPHandler::update_shared_memory()
{
  if(m_received_color_payload)
  {
    m_lamp_status_request->color.R = m_lamp_status_request_local.color.R;
    m_lamp_status_request->color.G = m_lamp_status_request_local.color.G;
    m_lamp_status_request->color.B = m_lamp_status_request_local.color.B;
    m_lamp_status_request->amplitude = m_lamp_status_request_local.amplitude;
    m_lamp_status_request->new_payload = true;
    m_received_color_payload = false;
  }
  if(m_received_mode_select)
  {
    m_lamp_status_request->lamp_mode = m_lamp_status_request_local.lamp_mode;
    m_received_mode_select = false;
    Serial.println("Updating shared mode");
    Serial.println(m_lamp_status_request->lamp_mode);
  }
  if(m_received_config)
  {
    m_lamp_status_request->effect_delay = m_lamp_status_request_local.effect_delay;
    m_lamp_status_request->effect_direction = m_lamp_status_request_local.effect_direction;
    m_lamp_status_request->color_increment = m_lamp_status_request_local.color_increment;
    m_received_config = false;
  }
  if(m_lamp_status_request_local.resync)
  {
    m_lamp_status_request->resync = true;
    m_lamp_status_request_local.resync = false;
  }
}

void UDPHandler::network_loop()
{
  udp_rx_message message;

  /* Process the messages received since the last call */
  for(uint8_t i = 0; i < UDP_QUEUE_LENGTH && m_rx_queue != NULL && xQueueReceive(m_rx_queue, &message, 0) == pdTRUE; i++)
  {
    /* Reset alive check timer (Rx direction) */
    m_last_alive_rx = millis();

    /* Store IP address of the master */
    m_master_ip = IPAddress(message.remote_ip);

    process_message(message.data, message.length);
    update_shared_memory();
  }

  unsigned long now = millis(); 

  /* Publish alive message */
  if( (now - m_last_alive_tx) > ALIVE_PERIOD_UDP)
  { 
    Serial.println("Publishing alive TX (UDP)");
    send_alive();
    m_last_alive_tx = now;
  }

  /* Handle loss of UDP communication. Go back to MQTT mode */
  if( (now - m_last_alive_rx) > (3*ALIVE_PERIOD_UDP))
  {   
    Serial.println("Lost UDP connection. Switch back to normal mode");
    m_lamp_status_request->lamp_mode = 1;
  }

}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
