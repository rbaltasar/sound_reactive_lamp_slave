/* Copy this file to network_credentials.h and fill in your own values.
 * network_credentials.h is ignored by git: never commit it, and never share a compiled firmware */

/* WiFi network (2.4 GHz) */
const char *ssid = "";
const char *password = "";

/* Login for the web page of the lamp. The page and the updates over WiFi are disabled if empty */
const char *ota_username = "";
const char *ota_password = "";

/* MQTT broker. Without a server the lamp works alone. Leave the user empty for a broker without login */
const char *mqtt_server = "";
const int mqtt_port = 1883;
const char *mqtt_username = "";
const char *mqtt_password = "";
