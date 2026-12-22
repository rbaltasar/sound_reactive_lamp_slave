#if !defined UDPHANDLER_H
#define UDPHANDLER_H

#if (ARDUINO >= 100)
 #include <Arduino.h>
#else
 #include <WProgram.h>
#endif

#include "config.h"
#include "LampConfig.h"
#include "common_datatypes.h"
#include "AsyncUDP.h"
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include "CommunicationHandler.h"

/* Number of received messages that can wait to be processed */
#define UDP_QUEUE_LENGTH 16

/* Received message, as handed over from the UDP task to the main loop */
struct udp_rx_message
{
  uint32_t remote_ip;
  uint8_t length; //Number of valid bytes in data
  uint8_t data[6 * NUM_MAX_LAMPS];
};

class UDPHandler : public CommunicationHandler
{

private:

  /* UDP client */
  AsyncUDP m_UDP;
  /* Received messages. The UDP callback runs in a different task than the main loop */
  QueueHandle_t m_rx_queue;
  /* Local shadow of lamp status for intermediate buffering */
  lamp_status m_lamp_status_request_local;
  /* Local states */
  bool m_received_mode_select, m_received_config, m_received_color_payload;
  /* Alive check timestamps */
  unsigned long m_last_alive_tx, m_last_alive_rx;
  IPAddress m_master_ip;

  /* Private functions */
  void synchronize(unsigned long delay_ms);
  UDP_Message_Id get_msg_id(uint8_t msgID);
  size_t get_min_msg_length(UDP_Message_Id msg_id);
  void on_packet(AsyncUDPPacket& packet);
  void process_message(const uint8_t* data, size_t length);
  void update_shared_memory();
  void send_alive();
  uint8_t compute_amplitude(uint8_t relative_amplitude);

public: 

  UDPHandler(lamp_status* lamp_status_request,timeSync* timer);
  ~UDPHandler();

  void begin();
  void stop();
  void configure(){}; //Nothing to do but overload needed
  void network_loop();

 
};

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
