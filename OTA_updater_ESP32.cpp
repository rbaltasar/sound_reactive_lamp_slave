#include "OTA_updater_ESP32.h"

OTAUpdater_ESP32::OTAUpdater_ESP32():
server(80),
m_username(NULL),
m_password(NULL),
m_started(false),
m_upload_authorized(false),
m_upload_successful(false)
{
  
}

/* Check the user credentials (HTTP basic authentication) */
bool OTAUpdater_ESP32::is_authorized()
{
  return server.authenticate(m_username, m_password);
}

/* An update additionally needs the custom header sent by our own update page */
bool OTAUpdater_ESP32::is_update_request_authorized()
{
  return is_authorized() && server.hasHeader("X-OTA-Update");
}

/* Start the update server. Can be called again to change the host name */
void OTAUpdater_ESP32::begin(const char* host_name, const char* username, const char* password)
{
  /* Never offer software updates without a password */
  if(username == NULL || password == NULL || strlen(username) == 0 || strlen(password) == 0)
  {
    Serial.println("No OTA credentials defined. OTA updates are disabled");
    return;
  }

  m_username = username;
  m_password = password;

  /*use mdns for host name resolution*/
  if (m_started) MDNS.end();
  if (!MDNS.begin(host_name)) {
    Serial.println("Error setting up MDNS responder! OTA only available through the IP address");
  }
  else Serial.printf("OTA updates: http://%s.local\n", host_name);

  /* The web server does not depend on the host name */
  if (m_started) return;
  m_started = true;

  /* Headers needed to authorize an update (the authorization header is always collected) */
  const char* header_keys[] = {"X-OTA-Update"};
  server.collectHeaders(header_keys, 1);

  /*return index page which is stored in serverIndex */
  server.on("/", HTTP_GET, [this]() {
    if(!is_authorized()) return server.requestAuthentication();
    server.sendHeader("Connection", "close");
    server.send(200, "text/html", serverIndex);
  });
  /*handling uploading firmware file */
  server.on("/update", HTTP_POST, [this]() {
    bool successful = m_upload_successful;
    m_upload_successful = false;

    if(!is_authorized()) return server.requestAuthentication();
    server.sendHeader("Connection", "close");
    if(!is_update_request_authorized())
    {
      server.send(403, "text/plain", "FORBIDDEN");
      return;
    }
    /* Only restart if there is a new firmware to boot */
    if(!successful)
    {
      server.send(500, "text/plain", "FAIL");
      return;
    }
    server.send(200, "text/plain", "OK");
    delay(500); //Give time to send the response
    ESP.restart();
  }, [this]() {
    handle_upload();
  });
  server.begin();
}

/* Write the received firmware file into the flash memory. Called for each received chunk */
void OTAUpdater_ESP32::handle_upload()
{
  HTTPUpload& upload = server.upload();

  if (upload.status == UPLOAD_FILE_START) {
    m_upload_successful = false;
    m_upload_authorized = is_update_request_authorized();
    if (!m_upload_authorized) {
      Serial.println("Unauthorized update attempt rejected");
      return;
    }
    Serial.printf("Update: %s\n", upload.filename.c_str());
    if (!Update.begin(UPDATE_SIZE_UNKNOWN)) { //start with max available size
      Update.printError(Serial);
    }
  }
  /* Ignore the content of unauthorized uploads */
  else if (!m_upload_authorized) {
    return;
  }
  else if (upload.status == UPLOAD_FILE_WRITE) {
    /* flashing firmware to ESP*/
    if (Update.write(upload.buf, upload.currentSize) != upload.currentSize) {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_END) {
    if (Update.end(true)) { //true to set the size to the current progress
      m_upload_successful = true;
      Serial.printf("Update Success: %u\nRebooting...\n", upload.totalSize);
    } else {
      Update.printError(Serial);
    }
  } else if (upload.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    Serial.println("Update aborted");
  }
}

void OTAUpdater_ESP32::OTA_handle()
{
  if (m_started) server.handleClient();
}


/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
