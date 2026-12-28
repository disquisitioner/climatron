/*
  Project:      Climatron - Your personal air quality monitoring robot
  Description:  Write sensor data to InfluxDB

  See README.md for target information and revision history
*/

#include "config.h"               // hardware and internet configuration parameters

// Only compile if InfluxDB enabled
#ifdef INFLUX
  #include "Arduino.h"
  #include <HTTPClient.h>
  #include "climatron.h"  // Climatron main header
  #include "secrets.h"              // private credentials for network, MQTT, weather provider
  #include "data.h"                 // Overall data and metadata naming scheme

  // Shared helper function
  extern void debugMessage(String messageText, uint8_t messageLevel);


  // Line protocol also requires escaping equals signs in tag values.
  static String escapeInfluxName(const String& value, bool tag)
  {
    String escaped;
    for (size_t i = 0; i < value.length(); i++) {
      const char c = value[i];
      if (c == ' ' || c == ',' || c == '\\' || (tag && c == '=')) {
        escaped += '\\';
      }
      escaped += c;
    }
    return escaped;
  }

  boolean post_influx(float temperatureF, float humidity, uint16_t co2, float pm25, float vocIndex, float noxIndex, uint8_t rssi)
  {
    String serverURL = "http://" + influxdbConfig.host + ":" + influxdbConfig.port +
      "/api/v2/write?org=" + influxdbConfig.org +
      "&bucket=" + influxdbConfig.bucket;

    String tags;
    tags.reserve(160);
    tags += "," TAG_KEY_DEVICE "=" + escapeInfluxName(hardwareDeviceType, true);
    tags += "," TAG_KEY_SITE "=" + escapeInfluxName(endpointPath.site, true);
    tags += "," TAG_KEY_LOCATION "=" + escapeInfluxName(endpointPath.location, true);
    tags += "," TAG_KEY_ROOM "=" + escapeInfluxName(endpointPath.room, true);
    tags += "," TAG_KEY_DEVICE_ID "=" + escapeInfluxName(endpointPath.deviceID, true);

    // Send both measurements in one request. InfluxDB assigns the timestamps.
    String requestBody;
    requestBody.reserve(512);
    requestBody += escapeInfluxName(influxdbConfig.envMeasurement, false);
    requestBody += tags;
    requestBody += " " VALUE_KEY_CO2 "=" + String(co2) + "i";
    if (isfinite(pm25)) requestBody += "," VALUE_KEY_PM25 "=" + String(pm25);
    if (isfinite(temperatureF)) requestBody += "," VALUE_KEY_TEMPERATURE "=" + String(temperatureF);
    if (isfinite(humidity)) requestBody += "," VALUE_KEY_HUMIDITY "=" + String(humidity);
    if (isfinite(vocIndex)) requestBody += "," VALUE_KEY_VOC "=" + String(vocIndex);
    if (isfinite(noxIndex)) requestBody += "," VALUE_KEY_NOX "=" + String(noxIndex);
    requestBody += '\n';
    requestBody += escapeInfluxName(influxdbConfig.devMeasurement, false);
    requestBody += tags;
    requestBody += " " VALUE_KEY_RSSI "=" + String(rssi) + "i";

    HTTPClient http;
    if (!http.begin(serverURL)) {
      debugMessage("InfluxDB HTTP initialization failed", 1);
      return false;
    }

    http.setConnectTimeout(timeConnectTimeoutSeconds * 1000);
    http.setTimeout(timeConnectTimeoutSeconds * 1000);
    http.addHeader("Authorization", "Token " + influxKey);
    http.addHeader("Content-Type", "text/plain; charset=utf-8");
    http.addHeader("Accept", "application/json");

    int httpCode = http.POST(requestBody);
    if (httpCode == HTTP_CODE_NO_CONTENT) {
      debugMessage("InfluxDB update successful", 1);
    }
    else if (httpCode <= 0) {
      debugMessage("InfluxDB connection issue: " + String(HTTPClient::errorToString(httpCode)), 1);
    }
    else {
      debugMessage("InfluxDB issue, HTTP code: " + String(httpCode) + ", response: " + http.getString(), 1);
    }
    http.end();
    return httpCode == HTTP_CODE_NO_CONTENT;
  }
#endif