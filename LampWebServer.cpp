#include "LampWebServer.h"
#include "FirmwareGuard.h"
#include "LampConfig.h"
#include "LampWebPage.h"
#include "fw_version.h"
#include <ESPmDNS.h>
#include <Update.h>
#include <WiFi.h>
#include <esp_ota_ops.h>

/* Only our own page and tools send this header. It prevents other web sites from changing the lamp
 * through the browser of an authenticated user */
static const char* CHANGE_HEADER = "X-OTA-Update";

LampWebServer::LampWebServer():
server(80),
m_username(NULL),
m_password(NULL),
m_started(false),
m_upload_authorized(false),
m_upload_successful(false),
m_restart_requested(false),
m_restart_time(0)
{

}

/* Check the user credentials (HTTP basic authentication) */
bool LampWebServer::is_authorized()
{
  return server.authenticate(m_username, m_password);
}

/* Check a request that changes something. Sends the answer if it is rejected */
bool LampWebServer::authorize_change()
{
  if(!is_authorized())
  {
    server.requestAuthentication();
    return false;
  }
  if(!server.hasHeader(CHANGE_HEADER))
  {
    server.send(403, "text/plain", "Forbidden");
    return false;
  }
  return true;
}

void LampWebServer::request_restart()
{
  m_restart_requested = true;
  m_restart_time = millis();
}

/* Start the web server. Only the first call has an effect */
void LampWebServer::begin(const char* host_name, const char* username, const char* password, std::function<void(JsonDocument&)> add_status)
{
  if(m_started) return;

  /* Never offer software updates without a password */
  if(strlen(username) == 0 || strlen(password) == 0)
  {
    Serial.println("No login defined. The web page and the updates are disabled");
    return;
  }

  m_username = username;
  m_password = password;
  m_add_status = add_status;

  if(MDNS.begin(host_name)) MDNS.addService("http", "tcp", 80);
  else Serial.println("Error setting up mDNS. The web page is only available through the IP address");

  /* The authorization header is always collected */
  const char* header_keys[] = {CHANGE_HEADER};
  server.collectHeaders(header_keys, 1);

  server.on("/", HTTP_GET, [this]() {
    if(!is_authorized()) return server.requestAuthentication();
    server.send_P(200, "text/html; charset=utf-8", LAMP_WEB_PAGE);
  });
  server.on("/status", HTTP_GET, [this]() {
    if(!is_authorized()) return server.requestAuthentication();
    send_status();
  });
  server.on("/settings", HTTP_POST, [this]() {
    if(authorize_change()) save_settings();
  });
  server.on("/restart", HTTP_POST, [this]() {
    if(!authorize_change()) return;
    server.send(200, "text/plain", "Restarting");
    request_restart();
  });
  server.on("/update", HTTP_POST, [this]() { finish_update(); }, [this]() { handle_upload(); });

  server.begin();
  m_started = true;
  Serial.printf("Web page: http://%s.local\n", host_name);
}

static const char* reset_reason_text()
{
  switch(esp_reset_reason())
  {
    case ESP_RST_POWERON: return "power on";
    case ESP_RST_SW: return "restart";
    case ESP_RST_PANIC: return "crash";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT: return "blocked";
    case ESP_RST_BROWNOUT: return "low voltage";
    default: return "other";
  }
}

void LampWebServer::send_status()
{
  /* Identifies the compiled firmware: the first bytes of its checksum */
  char build[17];
  esp_ota_get_app_elf_sha256(build, sizeof(build));

  DynamicJsonDocument status(1024);
  status["name"] = lamp_config.name();
  status["area"] = lamp_config.area();
  status["leds"] = lamp_config.num_leds();
  status["supply"] = lamp_config.supply();
  status["host"] = lamp_config.host_name();
  status["id"] = LampConfig::device_id();
  status["version"] = FW_VERSION;
  status["build"] = build;
  status["on_trial"] = FirmwareGuard::on_trial();
  status["rolled_back"] = FirmwareGuard::rolled_back();
  status["ip"] = WiFi.localIP().toString();
  status["rssi"] = WiFi.RSSI();
  status["uptime"] = (uint32_t)(esp_timer_get_time() / 1000000);
  status["reset_reason"] = reset_reason_text();
  status["free_memory"] = ESP.getFreeHeap();
  if(m_add_status) m_add_status(status);

  String text;
  serializeJson(status, text);
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", text);
}

void LampWebServer::save_settings()
{
  String name = server.arg("name");
  String area = server.arg("area");
  name.trim();
  area.trim();

  /* Newer than the others: keep the value if a tool does not send it */
  int supply = server.hasArg("supply") ? server.arg("supply").toInt() : lamp_config.supply();

  if(!lamp_config.save(name, area, server.arg("leds").toInt(), supply))
  {
    server.send(400, "text/plain", "Not saved: use a name of up to " + String(MAX_NAME_LENGTH) + " characters, " +
                String(MIN_LEDS) + " to " + String(MAX_LEDS) + " LEDs, and " + String(MIN_SUPPLY) + " to " +
                String(MAX_SUPPLY) + " mA");
    return;
  }
  server.send(200, "text/plain", "Saved");
  request_restart();
}

/* The upload is complete: send the result */
void LampWebServer::finish_update()
{
  bool successful = m_upload_successful;
  m_upload_successful = false;

  if(!authorize_change()) return;
  /* Only restart if there is a new firmware to boot */
  if(!successful)
  {
    server.send(400, "text/plain", "Update failed: " + (m_upload_error.isEmpty() ? String("no file received") : m_upload_error));
    m_upload_error = "";
    return;
  }
  server.send(200, "text/plain", "OK");
  request_restart();
}

/* Write the received firmware file into the flash memory. Called for each received chunk */
void LampWebServer::handle_upload()
{
  HTTPUpload& upload = server.upload();

  if(upload.status == UPLOAD_FILE_START)
  {
    m_upload_successful = false;
    m_upload_error = "";
    m_upload_authorized = is_authorized() && server.hasHeader(CHANGE_HEADER);
    /* Left over from an interrupted upload */
    if(m_upload_authorized && Update.isRunning()) Update.abort();
    return;
  }

  /* Ignore the content of unauthorized uploads, and the rest of a failed one */
  if(!m_upload_authorized || !m_upload_error.isEmpty()) return;

  if(upload.status == UPLOAD_FILE_WRITE) write_upload(upload);
  else if(upload.status == UPLOAD_FILE_END)
  {
    if(!Update.isRunning()) m_upload_error = "the file is empty";
    /* It also checks that the firmware is complete. true: the size was not known before */
    else if(Update.end(true)) m_upload_successful = true;
    else m_upload_error = Update.errorString();
  }
  else if(upload.status == UPLOAD_FILE_ABORTED)
  {
    Update.abort();
    Serial.println("Update aborted");
  }
}

void LampWebServer::write_upload(HTTPUpload& upload)
{
  if(!Update.isRunning())
  {
    /* An application has its description after the headers. The other files of the build folder
     * (bootloader, partitions) do not have it, and would not start */
    const size_t offset = sizeof(esp_image_header_t) + sizeof(esp_image_segment_header_t);
    uint32_t magic = 0;
    if(upload.currentSize >= offset + sizeof(magic)) memcpy(&magic, upload.buf + offset, sizeof(magic));
    if(upload.buf[0] != ESP_IMAGE_HEADER_MAGIC || magic != ESP_APP_DESC_MAGIC_WORD)
    {
      m_upload_error = "this is not a firmware for the lamp (use firmware.bin)";
      return;
    }
    if(!Update.begin(UPDATE_SIZE_UNKNOWN))
    {
      m_upload_error = Update.errorString();
      return;
    }
  }

  if(Update.write(upload.buf, upload.currentSize) != upload.currentSize)
  {
    m_upload_error = Update.errorString();
    Update.abort();
  }
}

void LampWebServer::handle()
{
  if(m_started) server.handleClient();
}

/*********************************************************************************************************
  END FILE
*********************************************************************************************************/
