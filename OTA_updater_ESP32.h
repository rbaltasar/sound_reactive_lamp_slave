#if !defined OTAUPDATER_ESP32_H
#define OTAUPDATER_ESP32_H

#if (ARDUINO >= 100)
 #include <Arduino.h>
#else
 #include <WProgram.h>
#endif

#include "config.h"
# include <WiFiClient.h>
# include <WebServer.h>
# include <ESPmDNS.h>
# include <Update.h>

/* Convert the value of a macro into a string */
#define OTA_STRINGIFY_VALUE(x) #x
#define OTA_STRINGIFY(x) OTA_STRINGIFY_VALUE(x)

class OTAUpdater_ESP32
{

private:

  WebServer server;
  
  /* Credentials needed to access the update pages */
  const char* m_username;
  const char* m_password;
  /* The web server is running */
  bool m_started;
  /* State of the current firmware upload */
  bool m_upload_authorized;
  bool m_upload_successful;

  bool is_authorized();
  bool is_update_request_authorized();
  void handle_upload();

  /*
   * Server Index Page
   * The X-OTA-Update header prevents other web sites from triggering an update through the browser of an authenticated user
   */
  const char* serverIndex = 
  "<p>This lamp runs a firmware for " OTA_STRINGIFY(NUM_LEDS) " LEDs</p>"
  "<form id='upload_form'>"
     "<input type='file' name='update' required>"
     "<input type='submit' value='Update'>"
  "</form>"
  "<div id='prg'>progress: 0%</div>"
  "<script>"
    "document.getElementById('upload_form').addEventListener('submit', function(e) {"
      "e.preventDefault();"
      "var prg = document.getElementById('prg');"
      "var xhr = new XMLHttpRequest();"
      "xhr.upload.addEventListener('progress', function(evt) {"
        "if (evt.lengthComputable) {"
          "prg.textContent = 'progress: ' + Math.round(evt.loaded / evt.total * 100) + '%';"
        "}"
      "});"
      "xhr.onload = function() { prg.textContent = xhr.responseText; };"
      "xhr.onerror = function() { prg.textContent = 'Connection error'; };"
      "xhr.open('POST', '/update');"
      "xhr.setRequestHeader('X-OTA-Update', '1');"
      "xhr.send(new FormData(this));"
    "});"
  "</script>";

public: 

  OTAUpdater_ESP32();
  void OTA_handle();
  void begin(const char* host_name, const char* username, const char* password);
  
};

#endif
/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
