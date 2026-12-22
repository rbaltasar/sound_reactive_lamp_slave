#if !defined LAMPWEBSERVER_H
#define LAMPWEBSERVER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebServer.h>
#include <functional>
#include "config.h"

/* Web page of the lamp: state, settings and software updates */
class LampWebServer
{

private:

  WebServer server;

  /* Credentials needed for everything */
  const char* m_username;
  const char* m_password;
  bool m_started;
  std::function<void(JsonDocument&)> m_add_status;

  /* State of the current firmware upload */
  bool m_upload_authorized;
  bool m_upload_successful;
  String m_upload_error;

  bool m_restart_requested;
  unsigned long m_restart_time;

  bool is_authorized();
  bool authorize_change();
  void request_restart();
  void send_status();
  void save_settings();
  void finish_update();
  void handle_upload();
  void write_upload(HTTPUpload& upload);

public:

  LampWebServer();
  /* add_status completes the answer of /status */
  void begin(const char* host_name, const char* username, const char* password, std::function<void(JsonDocument&)> add_status);
  void handle();

  bool is_started() const { return m_started; }
  /* It is time to restart the lamp. The answer was already sent */
  bool is_restart_due() const { return m_restart_requested && (millis() - m_restart_time) > 500; }
};

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
