/*
  Project:      Climatron - Your personal air quality monitoring robot
  Description:  screen related routines
*/

#include <Arduino.h>

// project
#include "config.h"
#include "climatron.h"

// ESP32 headers
#include <WiFi.h>
#include <esp_app_desc.h> // used to read embedded app version number

// third party
#include <TFT_eSPI.h>     // https://github.com/Bodmer/TFT_eSPI
#include <Measure.hpp>    // https://github.com/disquisitioner/Measure, utility class for collecting, processing, and reporting periodic data
#include "qrcodegen.h"    // https://github.com/nayuki/QR-Code-Generator

// https://fonts.google.com/specimen/Roboto
#include "ui/fonts/Roboto_Regular_12.h"
#include "ui/fonts/Roboto_Regular_16.h"  // Just used for Weather Forecast screen
#include "ui/fonts/Roboto_Regular_18.h"
#include "ui/fonts/Roboto_Regular_24.h"
#include "ui/fonts/Roboto_Regular_36.h"
#include "ui/fonts/Roboto_Bold_12.h"    // Just used for Weather Forecast screen
#include "ui/fonts/Roboto_Bold_36.h"
#include "ui/fonts/Roboto_Bold_60.h"

#define TFT_GREY 0x5AEB

// Shared helper function(s) and globals
extern uint8_t networkRSSIRead();
extern bool OWMAirPollutionRead();
extern bool OWMForecastRead();
extern int8_t sampleEvaluateSteadyTrend(Measure<kSampleCapacity>& samples,
    float variability, uint16_t requiredDeltas, float toleranceFraction);
extern void debugMessage(String messageText, uint8_t messageLevel);
extern uint16_t getWarningColor(uint8_t, float);
extern uint16_t getWarningTextColor(uint8_t, float);
extern TFT_eSPI display;
extern uint32_t timeLastReportMS;
extern Measure<kSampleCapacity> totalTemperatureF, totalHumidity, totalCO2, totalVOCIndex, totalPM25, totalNOxIndex;
extern struct SiteForecast owmSiteForecast;
extern uint8_t co2Range(float);
extern uint8_t pm25Range(float);
extern uint8_t vocRange(float);
extern uint8_t noxRange(float);

// Forward declarations for local functions to help make ordering in this file easier
void screenHelperGraph(uint16_t, uint16_t, uint16_t, uint16_t, Measure<kSampleCapacity>, uint8_t, String);
void screenHelperHeaderBar(uint16_t, uint16_t, String header);
void screenHelperAlert(const String &messageText, uint16_t fgColor, uint16_t bgColor, uint16_t borderColor);
String getWarningLabel(uint8_t, float);
void screenHelperWiFiStatus(uint16_t, uint16_t, uint16_t);
void screenHelperPostStatus(uint16_t, uint16_t, uint16_t, uint16_t);
void arcMeter(uint16_t, uint16_t, uint16_t, uint16_t);
void arcGauge(uint16_t, uint16_t, uint16_t, uint16_t);
uint16_t arcGaugeHeight(uint16_t);
uint16_t arcGaugeWidth(uint16_t);
void configIcon(uint16_t, uint16_t, uint32_t);

// Weather forecast drawing functions
void wxSunnyIcon(uint16_t, uint16_t, uint32_t);
void wxCloudyIcon(uint16_t, uint16_t, uint32_t);
void wxRainyIcon(uint16_t, uint16_t, uint32_t);
void wxPartlyCloudyIcon(uint16_t, uint16_t, uint32_t);
void wxSnowIcon(uint16_t, uint16_t, uint32_t);
void wxDay(String, uint16_t, uint16_t, uint32_t);
void wxTemperatures(uint16_t, uint16_t, uint16_t, uint16_t, uint32_t);
void wxHumidity(uint16_t, uint16_t, uint16_t, uint32_t);

// ***** Screen display routines, typically one per major screen ***** //
void screenPM25() 
{
  // screen layout assists in pixels
  const uint8_t yLabels = display.height() / 4; 
  const uint16_t  xOutdoorMargin = ((display.width() / 2) + kXMargins);
  const uint16_t  xIndoorPMCircle = (display.width() / 4);
  const uint16_t  xOutdoorPMCircle = (display.width()*3/4);
  constexpr uint16_t  yPMCircles = 150;
  constexpr uint16_t  circleRadius = 65;
  constexpr uint16_t circleInnerRadius = circleRadius * 8 / 10;
  uint16_t foregroundTextColor, backgroundColor, warningColor;

  debugMessage("screenPM25() start",1);

  // Draw header bar using appropriate color scheme
  backgroundColor = TFT_DARKGREY;
  foregroundTextColor = TFT_WHITE;

  screenHelperHeaderBar(foregroundTextColor, backgroundColor, "PM 2.5");

  // vertical separator for indoor/outdoor
  display.drawFastVLine((display.width() / 2), kYStatusRegion, display.height(), backgroundColor);

  // indoor/outdoor labels
  display.loadFont(Roboto_Regular_24);
  display.setTextColor(TFT_WHITE, TFT_BLACK, true);
  display.setTextDatum(MC_DATUM);
  display.drawString("Indoor", display.width()/4, yLabels);
  display.drawString("Outside", (display.width()*3/4), yLabels);

  display.setTextDatum(MC_DATUM);

  // Indoor
  warningColor = getWarningColor(PM_DATA, totalPM25.getCurrent());
  display.drawSmoothArc(xIndoorPMCircle, yPMCircles, circleRadius, circleInnerRadius, 0, 360, warningColor, TFT_BLACK);
  // value and label inside the circle
  display.loadFont(Roboto_Bold_36);
  display.setTextColor(warningColor, TFT_BLACK, true);
  display.drawFloat(totalPM25.getCurrent(), 1, xIndoorPMCircle, yPMCircles);
  
  // Outside
  if (OWMAirPollutionRead()) {
    warningColor = getWarningColor(PM_DATA,owmAirQuality.pm25);
    display.drawSmoothArc(xOutdoorPMCircle, yPMCircles, circleRadius, circleInnerRadius, 0, 360, warningColor, TFT_BLACK);
    // value and label inside the circle
    display.setTextColor(warningColor, TFT_BLACK, true); 
    display.drawFloat(owmAirQuality.pm25, 1, xOutdoorPMCircle, yPMCircles);
  }
  else
  {
    // handle this case with an error message
  }
  debugMessage("screenPM25() end", 1);
}

void screenVOC()
{
  // screen layout assists in pixels
  const uint16_t xArcCenter = (display.width()/2);
  const uint16_t yCircle = (display.height()*4/5);
  const uint16_t yValue = yCircle - 50;
  const uint8_t triangleWidth = 27;
  const uint8_t triangleHeight = 20;
  uint16_t foregroundColor;
  uint8_t warningIndex;
  uint16_t warningColor;

  debugMessage("screenVOC() start",1);

  warningIndex = vocRange(totalVOCIndex.getCurrent());
  warningColor = kWarningColor[warningIndex];
  foregroundColor = getWarningTextColor(VOC_DATA,totalVOCIndex.getCurrent());

  screenHelperHeaderBar(foregroundColor,warningColor,"VOC Level");

  display.setTextDatum(MC_DATUM);

  // Alert the user if VOCIndex has no data
  if (totalVOCIndex.getStored() == 0) {
    display.loadFont(Roboto_Regular_18);
    display.setTextColor(TFT_RED, TFT_BLACK, true);
    display.drawString("No data", xArcCenter, (display.height() / 2));
  }
  else {
    // Draw segmented arc showing color range and current VOCIndex in that range
    arcMeter(xArcCenter,yCircle,display.width(),warningIndex);

    // display value inside arc
    display.loadFont(Roboto_Bold_60);
    display.setTextColor(warningColor, TFT_BLACK, true); 
    display.drawFloat((totalVOCIndex.getCurrent() +.5), 0, xArcCenter, yValue);
    // if the trend is rising or falling, draw an appropriate triangle to indicate this
    uint16_t valueWidth = display.textWidth(String(uint16_t(totalVOCIndex.getCurrent() +.5)));
    const int8_t VOCDirection =
      sampleEvaluateSteadyTrend(totalVOCIndex, kSensorVOCVariability, kRequiredRisingDeltas, 0.25f);
    if (VOCDirection == 1) {
      display.fillTriangle((xArcCenter+(valueWidth/2)+5),yValue+18,(xArcCenter+(valueWidth/2)+5+triangleWidth),yValue+18,(xArcCenter+(valueWidth/2)+5+(triangleWidth/2)),((yValue+18)-triangleHeight),warningColor);
    }
    else if (VOCDirection == -1) {
      display.fillTriangle((xArcCenter+(valueWidth/2)+5),(yValue+18)-triangleHeight,(xArcCenter+(valueWidth/2)+5+triangleWidth),(yValue+18)-triangleHeight,(xArcCenter+(valueWidth/2)+5+(triangleWidth/2)),yValue+18,warningColor);
    }
    // display value label
    display.loadFont(Roboto_Regular_24);
    display.setTextColor(TFT_WHITE, TFT_BLACK, true);
    display.drawString(kWarningLabel[warningIndex], xArcCenter, yCircle);
  }
  debugMessage("screenVOC() end",1);
}

void screenNOX()
{
  // screen layout assists in pixels
  const uint16_t xArcCenter = (display.width()/2);
  const uint16_t yCircle = (display.height()*4/5);
  const uint16_t yValue = yCircle - 50;
  const uint8_t triangleWidth = 27;
  const uint8_t triangleHeight = 20;
  uint16_t foregroundColor;
  uint8_t warningIndex;
  uint16_t warningColor;

  debugMessage("screenNOX() start",1);

  warningIndex = noxRange(totalNOxIndex.getCurrent());
  warningColor = kWarningColor[warningIndex];
  foregroundColor = getWarningTextColor(NOX_DATA, totalNOxIndex.getCurrent());

  screenHelperHeaderBar(foregroundColor, warningColor, "NOx Level");

  display.setTextDatum(MC_DATUM);

  // If NOxIndex has no values, alert the user
  if (totalNOxIndex.getStored() == 0) {
    display.loadFont(Roboto_Regular_18);
    display.setTextColor(TFT_RED, TFT_BLACK, true);
    display.drawString("No data", xArcCenter, (display.height() / 2));
  }
  else {
    // Draw segmented arc showing color ranges and current NOxIndex in one of those ranges
    arcMeter(xArcCenter, yCircle, display.width(), warningIndex);

    // display value inside arc
    display.loadFont(Roboto_Bold_60);
    display.setTextDatum(MC_DATUM);
    display.setTextColor(warningColor, TFT_BLACK, true);
    display.drawFloat((totalNOxIndex.getCurrent() +.5), 0, xArcCenter, yValue);
    // if the trend is rising or falling, draw an appropriate triangle to indicate this
    uint16_t valueWidth = display.textWidth(String(uint16_t(totalNOxIndex.getCurrent() +.5)));
    const int8_t NOXDirection =
      sampleEvaluateSteadyTrend(totalNOxIndex, kSensorNOxVariability, kRequiredRisingDeltas, 0.25f);
    if (NOXDirection == 1) {
      display.fillTriangle((xArcCenter+(valueWidth/2)+5),yValue+18,(xArcCenter+(valueWidth/2)+5+triangleWidth),yValue+18,(xArcCenter+(valueWidth/2)+5+(triangleWidth/2)),((yValue+18)-triangleHeight),warningColor);
    }
    else if (NOXDirection == -1) {
      display.fillTriangle((xArcCenter+(valueWidth/2)+5),(yValue+18)-triangleHeight,(xArcCenter+(valueWidth/2)+5+triangleWidth),(yValue+18)-triangleHeight,(xArcCenter+(valueWidth/2)+5+(triangleWidth/2)),yValue+18,warningColor);
    }
    // display value label
    display.loadFont(Roboto_Regular_24);
    display.setTextColor(TFT_WHITE, TFT_BLACK, true);
    display.drawString(kWarningLabel[warningIndex], xArcCenter, yCircle);
  }
  debugMessage("screenNOX() end",1);
}

void screenCO2()
{
  // screen layout assist(s) in pixels
  const uint16_t yValue = (display.height()*2/5);
  uint16_t foregroundColor, warningColor;

  debugMessage("screenCO2() start",1);

  warningColor = getWarningColor(CO2_DATA,totalCO2.getCurrent());
  foregroundColor = getWarningTextColor(CO2_DATA,totalCO2.getCurrent());
  screenHelperHeaderBar(foregroundColor, warningColor, "Recent CO2 Values");

  display.loadFont(Roboto_Regular_36);

  // if CO2 values are not yet available, display "NA"
  if (totalCO2.getStored() == 0) {
    display.setTextColor(TFT_RED, TFT_BLACK, true);
    display.setTextDatum(MC_DATUM);
    display.drawString("NA", (display.width() / 2), (display.height() / 2));
  }
  else {
    // display generalized CO₂ level
    display.setTextDatum(BL_DATUM);
    display.setTextColor(warningColor, TFT_BLACK, true);
    display.drawString(getWarningLabel(CO2_DATA,totalCO2.getCurrent()),kXMargins, yValue - 3);

    // display current CO₂ value
    display.setTextDatum(BR_DATUM);
    display.setTextColor(TFT_WHITE, TFT_BLACK, true);
    display.drawString((String(uint16_t(totalCO2.getCurrent())) + "ppm"), (display.width()-(2*kXMargins)), yValue - 3);

    // recent CO₂ graph
    screenHelperGraph(kXMargins, yValue, (display.width()-(2*kXMargins)),((display.height()-yValue)-kYMargins), totalCO2, CO2_DATA, "");
  }
  debugMessage("screenCO2() end",1);
}

void screenHelperHeaderBar(uint16_t foregroundColor, uint16_t bgcolor, String header)
{
  // screen layout assists in pixels
  const uint8_t yStatusRegionFloor = kYStatusRegion - 7;
  const uint8_t yLabels = display.height() / 4; 
  constexpr uint8_t kHelperXSpacing = 3;
  constexpr uint8_t wifiBarHeightIncrement = 3;
  constexpr uint8_t wifiBarWidth = 3;
  constexpr uint8_t wifiBarSpacing = 5;
  constexpr uint8_t kIconHeight = 20;
  constexpr uint8_t kIconWidth = 20;
  uint16_t iconforegroundColor;

  debugMessage("screenHelperHeaderBar() start",1);

  display.loadFont(Roboto_Regular_18);

  display.fillScreen(TFT_BLACK);

  // Draw header bar background and set matching text color based on
  // values passed in
  display.fillRect(0,0,display.width(),kYStatusRegion, bgcolor);
  display.setTextColor(foregroundColor, bgcolor, true);

  // screen helpers in status region
  // screenHelperWiFiStatus((display.width() - kXMargins - ((5*wifiBarWidth)+(4*wifiBarSpacing))), yStatusRegionFloor, wifiBarWidth, wifiBarHeightIncrement, wifiBarSpacing);
  screenHelperWiFiStatus((display.width() - kXMargins - kIconWidth), yStatusRegionFloor, bgcolor);
  
  #if defined(MQTT) || defined(INFLUX) || defined(HASSIO_MQTT) || defined(THINGSPEAK)
    if ((timeLastReportMS == 0) || ((millis() - timeLastReportMS) >= (timeReportMS * reportFailureThreshold))) {
      // we haven't successfully written to a network endpoint at all or before the reportFailureThreshold
      // display.drawBitmap(initialX, initialY, checkmark_12x15, 12, 15, TFT_BLACK);
      iconforegroundColor = TFT_RED;
      debugMessage(String("Post status in header bar is false"),2);
    }
    else {
      iconforegroundColor = TFT_BLACK;
      //display.drawiBtmap(initialX, initialY, checkmark_12x15, 12, 15, TFT_BLACK);
      debugMessage(String("Post status in header bar is true"),2);
    }
    //screenHelperPostStatus(((display.width() - kXMargins - ((5*wifiBarWidth)+(4*wifiBarSpacing)))-(kHelperXSpacing + kIconWidth)), (yStatusRegionFloor-kIconHeight), foregroundColor, bgColor);
    screenHelperPostStatus((display.width() - kXMargins - (2 * kIconWidth) - kHelperXSpacing), (kYStatusRegion-24), iconforegroundColor, bgcolor);
  #endif

  // header bar label
  // display.setFreeFont(&FreeSans12pt7b);
  display.setTextDatum(L_BASELINE);
  display.drawString(header, ((display.width()/2)-(display.textWidth(header)/2)), yStatusRegionFloor);

  debugMessage("screenHelperHeaderBar() end",1);
}

void screenHelperWiFiStatus(uint16_t x, uint16_t y, uint16_t bgColor)
// void screenHelperWiFiStatus(uint16_t initialX, uint16_t initialY, uint8_t barWidth, uint8_t barHeightIncrement, uint8_t barSpacing)
// Description: helper function for screenXXX() routines drawing WiFi RSSI strength
// Parameters: 
// Output : NA
// Improvement : error handling for initialX, initialY, and overall width and height
//  dedicated icon type for no WiFi?
{
  debugMessage("screenHelperWiFiStatus() start",1);

  uint16_t circleColor, arcOneColor, arcTwoColor;

  constexpr uint8_t dotRadius = 2;  
  const uint16_t cx = x + 10;
  const uint16_t cy = y - dotRadius;

  hardwareData.rssi = networkRSSIRead();

  if (hardwareData.rssi > 80) {
    // not usable internet, all black
    circleColor = TFT_BLACK;
    arcOneColor = TFT_BLACK;
    arcTwoColor = TFT_BLACK;
    // add debug message
  }
  if (hardwareData.rssi > 70) {
    // poor internet, circle white, arcs black
    circleColor = TFT_WHITE;
    arcOneColor = TFT_BLACK;
    arcTwoColor = TFT_BLACK;
    // add debug message
  }
  if (hardwareData.rssi > 60) {
    // moderate internet, circle and first arc white, last arc black
    circleColor = TFT_WHITE;
    arcOneColor = TFT_WHITE;
    arcTwoColor = TFT_BLACK;
    // add debug message
  }
  else {
    // excellent internet, all white
    circleColor = TFT_WHITE;
    arcOneColor = TFT_WHITE;
    arcTwoColor = TFT_WHITE;
    // add debug message
  }

  // signal circle
  display.fillSmoothCircle(cx, cy, dotRadius, circleColor, bgColor);

  // Inner signal arc: 4 pixels thick
  display.drawSmoothArc(cx, cy, 9, 6, 135, 225, arcOneColor, bgColor, false);

  // Outer signal arc: 4 pixels thick.
  display.drawSmoothArc(cx, cy, 16, 13, 135, 225, arcTwoColor, bgColor, false);

  debugMessage("screenHelperWiFiStatus() end",1);
}

void screenHelperPostStatus(uint16_t x, uint16_t y, uint16_t foregroundColor, uint16_t bgColor) 
{
  debugMessage(String("screenHelperPostStatus() start"), 1); 

    constexpr int16_t W = 10;
    constexpr int16_t H = 16;

    constexpr int16_t R_OUT = 8;
    constexpr int16_t R_IN  = 7;

    const int16_t cx = x + W / 2;
    const int16_t cy = y + 9;

    const int16_t yTop = y + 5;
    const int16_t yMid = y + 5;
    const int16_t yBot = y + 10;

    float theta;

    theta = 180.0*atan(((float)W)/(H))/PI;
    display.drawSmoothArc(cx,cy+(H/2),H+4,0,180-theta,180+theta,foregroundColor,bgColor,false);
    display.drawSmoothArc(cx,cy-(H/2),H+4,0,360-theta,theta    ,foregroundColor,bgColor,false);
    display.fillRect(cx-W-1,cy-(H/2),2*(W+1)+1,H,foregroundColor);
    display.drawSmoothArc(cx,cy-H-4,H+4,H+3,360-theta,theta,bgColor,foregroundColor,false);

  debugMessage(String("screenHelperPostStatus() end"), 1);   
}

static uint16_t screenHelperQRCodeSize(int moduleCount)
{
  return (moduleCount + 2 * kQRQuietZone) * kQRCodeScaling;
}

// The origin is the top-left pixel of the QR code, including its quiet zone.
static bool screenHelperQRCode(const uint8_t qrcode[], int32_t originX, int32_t originY)
{
  debugMessage("screenHelperQRCode() begin", 1);

  const uint8_t moduleCount = qrcodegen_getSize(qrcode);
  const uint16_t qrSize = screenHelperQRCodeSize(moduleCount);
  if (originX < 0 || originY < 0 ||
      originX > display.width() - qrSize || originY > display.height() - qrSize)
  {
    debugMessage("QR code does not fit on the screen", 1);
    return false;
  }

  const int32_t firstModuleX = originX + kQRQuietZone * kQRCodeScaling;
  const int32_t firstModuleY = originY + kQRQuietZone * kQRCodeScaling;

  display.startWrite();

  // Clear QR code area to white
  display.fillRect(originX, originY, qrSize, qrSize, TFT_WHITE);

  // Draw black QR code modules
  for (uint8_t y = 0; y < moduleCount; y++)
  {
    for (uint8_t x = 0; x < moduleCount; x++)
    {
      if (qrcodegen_getModule(qrcode, x, y))
      {
        display.fillRect(
          firstModuleX + x * kQRCodeScaling,
          firstModuleY + y * kQRCodeScaling,
          kQRCodeScaling,
          kQRCodeScaling,
          TFT_BLACK
        );
      }
    }
  }
  display.endWrite();
  debugMessage("screenHelperQRCode() end", 1);
  return true;
}

bool screenWebPortalStart(String url)
{
  debugMessage("screenWebPortalStart() begin", 1);

  // screen layout assists in pixels
  const uint16_t screenXCenter = display.width() / 2;
  const uint16_t qrMidY = display.height() / 3;

  display.fillScreen(TFT_BLACK);
  display.loadFont(Roboto_Regular_18);
  display.setTextColor(TFT_WHITE, TFT_BLACK, true);
  display.setTextDatum(MC_DATUM);

  uint8_t scratch[qrcodegen_BUFFER_LEN_FOR_VERSION(kQRCodeVersion)];
  uint8_t qrcode[qrcodegen_BUFFER_LEN_FOR_VERSION(kQRCodeVersion)];
  bool qrDrawn = false;
  if (qrcodegen_encodeText(url.c_str(), scratch, qrcode,
                           qrcodegen_Ecc_LOW, 1, kQRCodeVersion,
                           qrcodegen_Mask_AUTO, false))
  {
    const uint16_t qrSize = screenHelperQRCodeSize(qrcodegen_getSize(qrcode));
    const uint16_t originX = screenXCenter - qrSize / 2;
    const uint16_t originY = qrMidY - qrSize / 2;
    qrDrawn = screenHelperQRCode(qrcode, originX, originY);
  }
  else
  {
    debugMessage("Portal QR encoding failed", 1);
  }

  const uint16_t messageY = qrDrawn ? display.height() * 5 / 6 : display.height() / 2;
  display.drawString("Configure Climatron at", screenXCenter, messageY);
  display.drawString(url, screenXCenter, messageY + display.fontHeight() + 4);

  debugMessage("screenWebPortalStart() end", 1);
  return qrDrawn;
}

bool screenWiFiSetup(const String &ssid, const String &url)
{
  display.fillScreen(TFT_BLACK);
  display.loadFont(Roboto_Regular_18);
  display.setTextColor(TFT_WHITE, TFT_BLACK, true);
  display.setTextDatum(MC_DATUM);

  String escapedSSID = ssid;
  escapedSSID.replace("\\", "\\\\");
  escapedSSID.replace(";", "\\;");
  escapedSSID.replace(",", "\\,");
  escapedSSID.replace(":", "\\:");
  escapedSSID.replace("\"", "\\\"");

  const String payloads[] = {"WIFI:T:nopass;S:" + escapedSSID + ";;", url};
  const char *const labels[] = {"1. Join Wi-Fi", "2. Open setup"};
  const char *const details[] = {ssid.c_str(), url.c_str()};
  const int32_t width = display.width();
  const int32_t height = display.height();
  const int32_t fontHeight = display.fontHeight();
  const int32_t qrTop = fontHeight + 8;
  const int32_t qrHeight = height - 2 * qrTop;

  uint8_t scratch[qrcodegen_BUFFER_LEN_FOR_VERSION(kQRCodeVersion)];
  uint8_t qrcode[qrcodegen_BUFFER_LEN_FOR_VERSION(kQRCodeVersion)];
  bool allDrawn = true;

  for (int32_t column = 0; column < 2; ++column)
  {
    const int32_t left = column * width / 2;
    const int32_t columnWidth = (column + 1) * width / 2 - left;
    const int32_t midpoint = left + columnWidth / 2;

    display.drawString(labels[column], midpoint, qrTop / 2);
    display.drawString(details[column], midpoint, height - qrTop / 2);

    bool drawn = false;
    if (qrcodegen_encodeText(payloads[column].c_str(), scratch, qrcode,
                             qrcodegen_Ecc_LOW, 1, kQRCodeVersion,
                             qrcodegen_Mask_AUTO, false))
    {
      const int32_t qrSize = screenHelperQRCodeSize(qrcodegen_getSize(qrcode));
      if (qrSize <= columnWidth && qrSize <= qrHeight)
      {
        drawn = screenHelperQRCode(qrcode, left + (columnWidth - qrSize) / 2,
                                   qrTop + (qrHeight - qrSize) / 2);
      }
    }
    allDrawn = allDrawn && drawn;
  }

  return allDrawn;
}

void screenHelperGraph(uint16_t initialX, uint16_t initialY, uint16_t width, uint16_t height, Measure<kSampleCapacity> measure, uint8_t datatype, String xLabel)
{
  uint8_t stored, capacity;
  int8_t loop; // upper bound is kSampleCapacity definition (size of Measure retained storage)
  uint16_t text1Width, text1Height, graphLineY;
  uint16_t deltaX, x, y, xp, yp;  // graphing positions
  uint16_t warningColor;
  float minValue, maxValue, value, range, average;
  bool firstpoint = true;

  // screen layout assists in pixels
  uint8_t labelSpacer = 2;

  debugMessage("screenHelperGraph() start",1);

  stored   = measure.getStored();
  capacity = measure.getCapacity();

  display.fillRect(initialX,initialY,width,height,TFT_BLACK);

  // Save ourselves some work if we don't have data to plot
  if(stored == 0) {
    xLabel = "Awaiting samples";
    minValue = 0;    // Nothing to plot so arbitrarily set min and max to produce a y axis, but
    maxValue = 100;  // might be good to make this smarter (perhaps don't try plotting at all)
  }
  else {
    // Scan the array for min/max, only checking valid values in retained storage
    for(loop=capacity-stored;loop<capacity;loop++) {
      value = measure.getMember(loop);  // As we use 'value' a lot here...
      if(firstpoint == true) {
        // This is our first data point. Initialize min/max
        minValue = value;
        maxValue = value;
        firstpoint = false;
        continue;
      }
      if(value < minValue) minValue = value;
      if(value > maxValue) maxValue = value;
    }
    debugMessage(String("Min sample value is ") + minValue + ", max is " + maxValue, 2);

    // Since we have data, attempt to scale graph area based on range in data values but with some
    // padding above and below the graphed data itself.  Also have max and min labels
    // as multiples of 10.
    range = maxValue - minValue;
    if(range < 10.0) range = 50.0;
    average = (maxValue + minValue)/2.0;
    maxValue = (int16_t)(10.0 * ceil((average + range)/10.0));
    minValue = (int16_t)(10.0 * floor((average - range)/10.0));
  }

  display.loadFont(Roboto_Regular_12);
  display.setTextDatum(TL_DATUM);
  display.setTextColor(TFT_WHITE, TFT_BLACK, true);

  // draw the X axis description, if provided
  text1Height = display.fontHeight();
  if (strlen(xLabel.c_str())) {
    graphLineY = initialY + height - text1Height - labelSpacer;
    text1Width = display.textWidth(xLabel);
    display.drawString(xLabel, (((initialX + width)/2) - (text1Width/2)), (initialY + height - text1Height));
  }
  else {
    // there is no X axis label so use the entire height
    graphLineY = initialY + height;
  }

  // calculate text width and height of longest Y axis label (which we assume is the max value label)
  text1Width = display.textWidth(String(maxValue));
  text1Height = display.fontHeight(); 
  uint16_t graphLineX = initialX + text1Width + labelSpacer;

  // Draw vertical axis
  display.drawFastVLine(graphLineX,initialY,(graphLineY-initialY), TFT_WHITE);
  // Draw horizontal axis
  display.drawFastHLine(graphLineX,graphLineY,(width-graphLineX),TFT_WHITE);
  
  // draw top Y axis label
  display.drawString(String(int16_t(maxValue)), initialX, initialY);

  // draw bottom Y axis label
  display.drawString(String(int16_t(minValue)), initialX, graphLineY-text1Height);

  // Plot however many data points we have both with filled circles at each
  // point and lines connecting the points.  Color the filled circles with the
  // appropriate warning level color for the type of data being graphed.
  deltaX = ((width-graphLineX) - 10) / (kSampleCapacity-1);  // X distance between points, 10 pixel padding for Y axis
  firstpoint = true;  // Reset for plotting use
  for(loop=capacity-stored;loop<capacity;loop++) {
    x = graphLineX + 10 + (loop*deltaX);  // Include 10 pixel padding for Y axis
    y = graphLineY - (((measure.getMember(loop) - minValue)/(maxValue-minValue)) * (graphLineY-initialY));
    debugMessage(String("Graph position ") + loop + "'s y value is " + y,2);

    if(firstpoint) {
      // If this is the first drawn point then don't try to draw a line
      firstpoint = false;
      xp = x;
      yp = y;
    }
    else {
      // Draw line from previous point (if one) to this point
      display.drawLine(xp,yp,x,y,TFT_WHITE);
    }

    // Draw a filled circle representing the data value, using the warning color scheme appropriate for
    // the specified sensor data type.
    warningColor = getWarningColor(datatype,measure.getMember(loop));
    display.fillSmoothCircle(x, y, 4, warningColor);

    // redraw the last circle to eliminate the line overdrawn on it
    if (!firstpoint)
      display.fillSmoothCircle(xp, yp, 4, warningColor);

    // Save x & y of this point to use as previous point for next one.
    xp = x;
    yp = y;
  }
  debugMessage("screenHelperGraph() end",1);
}

void screenInitialize() {
  debugMessage("screenInitialize() begin",1);

  uint16_t messageDebugX = display.width() / 2;
  constexpr uint16_t messageDebugY = 180;

  display.fillScreen(TFT_BLACK);

  display.loadFont(Roboto_Regular_36);
  screenHelperAlert("Initializing",TFT_WHITE,TFT_BLACK,TFT_BLUE);

  display.loadFont(Roboto_Regular_12);
  display.setTextDatum(MC_DATUM);
  display.setTextColor(TFT_WHITE, TFT_BLACK, true);

  display.drawString(endpointPath.deviceID,messageDebugX,messageDebugY);
  String messageText = String("MAC address: ") + String(ESP.getEfuseMac(), HEX);
  display.drawString(messageText,messageDebugX,messageDebugY+20);
  const esp_app_desc_t* app = esp_app_get_description();
  messageText = String("version ") + app->version + " born " + app->date;
  display.drawString(messageText, messageDebugX, messageDebugY+40);

  debugMessage("screenInitialize() end",1);
}

// Determine the right warning label to use for an arbitrary sensor data value given
// the type of data in question.
String getWarningLabel(uint8_t datatype, float datavalue)
{
  switch(datatype) {
    case CO2_DATA:
      return(kWarningLabel[co2Range(datavalue)]);
    case VOC_DATA:
      return(kWarningLabel[vocRange(datavalue)]);
    case NOX_DATA:
      return(kWarningLabel[noxRange(datavalue)]);
    case PM_DATA:
      return(kWarningLabel[pm25Range(datavalue)]);
    case TEMP_DATA:
      // Alternatively could explicitly return TFT_GREEN & TFT_YELLOW for temperature 
      // & humidity comfort zones but using kWarningColor[0] and kWarningColor[1] provides 
      // configurable consistency with other warning/comfort coloration
      if( (datavalue < kSensorTempFComfortMin) || (datavalue > kSensorTempFComfortMax) ) return(kWarningLabel[1]); // "Fair"
      else return(kWarningLabel[0]);  // "Good"
    case HUM_DATA:
      if( (datavalue < kSensorHumidityComfortMin) || (datavalue > kSensorHumidityComfortMax) ) return(kWarningLabel[1]); // "Fair"
      else return(kWarningLabel[0]); // "Good"
    default:
      return(kWarningLabel[0]);
  }
}

/**
 * @brief Truncate a string to fit within a maximum pixel width by appending an ellipsis.
 *
 * Uses the currently active TFT_eSPI font/text settings to measure rendered pixel width.
 * If the string exceeds @p maxWidthPixels, it is truncated and "..." is appended.
 *
 * @param s    Input string to be truncated if necessary.
 * @param maxWidthPixels Maximum allowed rendered pixel width (pixels).
 *
 * @return A string guaranteed to render at <= @p maxWidthPixels pixels (or empty if even "..." won't fit).
 */
static String ellipsizeToWidth(const String &s, uint16_t maxWidthPixels) {
  if ((uint16_t)display.textWidth(s) <= maxWidthPixels) return s;

  String text = s;
  text.trim();

  const String ell = "...";
  const uint16_t ellWidth = (uint16_t)display.textWidth(ell);
  if (ellWidth > maxWidthPixels) return "";

  int16_t lo = 0;
  int16_t hi = (int16_t)text.length();
  int16_t best = 0;

  while (lo <= hi) {
    int16_t mid = (int16_t)((lo + hi) / 2);
    String candidate = text.substring(0, mid);
    candidate.trim();

    uint16_t w = (uint16_t)display.textWidth(candidate);
    if ((uint16_t)(w + ellWidth) <= maxWidthPixels) {
      best = mid;
      lo = (int16_t)(mid + 1);
    } 
    else {
        hi = (int16_t)(mid - 1);
    }
  }

  String result = text.substring(0, best);
  result.trim();

  // Avoid awkward trailing punctuation before "..."
  while (result.length() > 0) {
    char c = result[result.length() - 1];
    if (c == ' ' || c == '.' || c == ',' || c == ':' || c == ';' || c == '-') 
      result.remove(result.length() - 1);
    else 
      break;
  }

  return result + ell;
}

/**
 * @brief Split a message into one or two lines using pixel width and word boundaries.
 *
 * Attempts to split on a single space such that line 1 fits without truncation and
 * any truncation (ellipsis) represents the end of the overall message (i.e., is applied
 * to line 2 only). If no word-boundary split can produce a non-truncated line 1, the
 * function falls back to a single-line ellipsized result.
 *
 * @param s           Input message to split.
 * @param line1       Output: first line of text.
 * @param line2       Output: second line of text (empty if not used).
 * @param maxWidthPixels    Maximum allowed rendered pixel width for each line (pixels).
 *
 * @note This function relies on the current TFT_eSPI font/text settings for measurements.
 */
void textSplitTwoLines(
  const String &s,
  String &line1,
  String &line2,
  uint16_t maxWidthPixels
) 
{

  if (s.length() == 0 || maxWidthPixels == 0) {
    line1 = "";
    line2 = "";
    return;
  }

  if ((uint16_t)display.textWidth(s) <= maxWidthPixels) {
    line1 = s;
    line2 = "";
    return;
  }

  String text = s;
  text.trim();

  const uint16_t len = (uint16_t)text.length();

  int16_t bestSplit = -1;
  uint16_t bestLine1Width = 0;
  uint32_t bestOverflowScore = 0xFFFFFFFFUL; // initally guaranteed to be > than any real overflow score 

  for (uint16_t loop = 1; loop + 1 < len; loop++) {
    if (text[loop] != ' ') continue;
    if (text[loop - 1] == ' ' || text[loop + 1] == ' ') continue;

    String a = text.substring(0, loop);   a.trim();
    String b = text.substring(loop + 1);  b.trim();

    const uint16_t widthA = (uint16_t)display.textWidth(a);
    if (widthA > maxWidthPixels) continue; // line1 must fit WITHOUT ellipsis

    const uint16_t widthB = (uint16_t)display.textWidth(b);
    const uint16_t overflow2 = (widthB > maxWidthPixels) ? (uint16_t)(widthB - maxWidthPixels) : 0;

    const uint32_t score = (uint32_t)overflow2;

    if (widthA > bestLine1Width || (widthA == bestLine1Width && score < bestOverflowScore)) {
      bestLine1Width = widthA;
      bestOverflowScore = score;
      bestSplit = (int16_t)loop;
    }
  }

  if (bestSplit >= 0) {
    line1 = text.substring(0, (uint16_t)bestSplit);        line1.trim();
    line2 = text.substring((uint16_t)bestSplit + 1);       line2.trim();

    if ((uint16_t)display.textWidth(line2) > maxWidthPixels) {
      line2 = ellipsizeToWidth(line2, maxWidthPixels);
    }
    return;
  }

  line1 = ellipsizeToWidth(text, maxWidthPixels);
  line2 = "";
}

/**
 * @brief Draw a centered, rounded rectangle containing a one or two line message.
 *
 * The message is split using pixel width measurements and word boundaries. If the message
 * is too long, truncation is applied at the end of the overall message (ellipsis on line 2
 * only, or on line 1 if it must be single-line). The rounded rectangle and text are constrained
 * to stay within the display and within a horizontal safe region defined by @p kXMargins.
 *
 * The rectangle is centered vertically, with text positioned padY pixels below its top edge.
 *
 * @param messageText Message to render inside the rounded rectangle.
 * @param fgColor   Text color.
 * @param bgColor   Rounded rectangle fill color (also used as text background color).
 * @param borderColor Rounded rectangle outline color.
 * @param kXMargins    Horizontal safe margin in pixels applied to both left and right edges.
 *
 * @note Set the desired font and text size on @p display before calling this function.
 */
void screenHelperAlert( const String &messageText, uint16_t fgColor, uint16_t bgColor, uint16_t borderColor)
{
  debugMessage(String("screenHelperAlert start()"),1);

  display.setTextColor(fgColor, bgColor, true);
  display.setTextPadding(0);

  const uint16_t screenW = display.width();
  const uint16_t screenH = display.height();

  const int16_t safeLeft  = kXMargins;
  const int16_t safeW = screenW - (2 * kXMargins);
  if (safeW <= 0) return;

  const uint8_t lineHeight = display.fontHeight();

  uint8_t lineSpacing = lineHeight / 4;
  if (lineSpacing < 2)  lineSpacing = 2;
  if (lineSpacing > 10) lineSpacing = 10;

  const uint8_t padX = max(6, display.textWidth("M") / 2);
  const uint8_t padY = max(4, lineHeight / 4);

  uint8_t rectRadius = constrain((lineHeight / 3), 6, 18);

  const uint16_t maxWidthPixels = safeW - 2 * padX;

  String line1, line2;
  textSplitTwoLines(messageText, line1, line2, maxWidthPixels);

  const bool twoLines = (line2.length() > 0);

  const uint16_t w1 = display.textWidth(line1);
  const uint16_t w2 = twoLines ? display.textWidth(line2) : 0;
  const uint16_t textW = max(w1, w2);

  const uint16_t textH = twoLines
    ? (2 * lineHeight + lineSpacing)
    : lineHeight;

  uint16_t rectW = textW + padX * 2;
  uint16_t rectH = textH + padY * 2;

  int16_t rectX = safeLeft + (safeW - rectW) / 2;
  int16_t rectY = (screenH - rectH) / 2;

  const int16_t maxRectX = safeLeft + safeW - rectW;
  if (rectX < safeLeft) rectX = safeLeft;
  if (rectX > maxRectX) rectX = maxRectX;

  if (rectY < 0) rectY = 0;
  if (rectY + rectH > screenH) rectY = screenH - rectH;

  const int16_t rectCenterX = rectX + rectW / 2;

  display.fillRoundRect(rectX, rectY, rectW, rectH, rectRadius, bgColor);
  display.drawRoundRect(rectX, rectY, rectW, rectH, rectRadius, borderColor);

  display.setTextDatum(TC_DATUM);
  const int16_t textTopY = rectY + padY;

  display.drawString(line1, rectCenterX, textTopY);
  if (twoLines) {
    display.drawString(line2, rectCenterX,
                   textTopY + lineHeight + lineSpacing);
  }

  debugMessage(String("screenHelperAlert end()"), 1);
}

// Draw an "arc meter" to use in portraying the relative quality of an environmental value using a
// four tier scale from worst through good and using the colors specified by the warning color scheme .
// Can draw the arc meter at any size based on an (x,y) coordinate for its center and the desired
// overeall width of the meter itself. Will also display a dot in the proper tier corresponding to 
// a specicifed quality rating on the range [0-3] with 0 = good and 3 = bad as reflected by the
// warning color scheme.
// 
// Does not check that the arc will fit on screen (or be large enough to be clearly legible).
//
// Only draws the arc meter, so displaying the current numerical value or adding a label needs to be
// handled separately.
void arcMeter(uint16_t xcenter, uint16_t ycenter, uint16_t width, uint16_t quality)
{
  // screen layout assists in pixels
  const uint16_t arcOuterRadius = 0.5 + (0.9 * width/2);
  const uint16_t arcInnerRadius = 0.5 + (0.7 * width/2);

  // draw segmented arcs. First and last segments are drawn with rounded ends so are rendered first,
  // interior segments with straight ends are then added over the top.  Drawing order matters here.
  display.drawSmoothArc(xcenter,ycenter,arcOuterRadius,arcInnerRadius,180,270, kWarningColor[3],TFT_BLACK, true);
  display.drawSmoothArc(xcenter,ycenter,arcOuterRadius,arcInnerRadius,90,180, kWarningColor[0],TFT_BLACK, true);
  display.drawSmoothArc(xcenter,ycenter,arcOuterRadius,arcInnerRadius,180,225, kWarningColor[2],TFT_BLACK, false);
  display.drawSmoothArc(xcenter,ycenter,arcOuterRadius,arcInnerRadius,135,180, kWarningColor[1],TFT_BLACK, false);

  // Add an indicator dot in the zone in the arc that corresponds to the specified quality value. Confirms
  // that the quality value is in the valid range before drawing.
  if( (quality >= 0) && (quality <= 3)) {
    uint16_t dotrblack = 0.075*(width/2);  // radius of the black ring surrounding the indicator dot
    uint16_t dotrwhite = 0.05*(width/2);   // radius of the white circle inside the surrounding ring
    double angle = (22.5 + (quality * 45.0)) * PI / 180.0;  // Convert to radians for cos() and sin() below

    uint16_t xdot = xcenter - (0.5+(cos(angle) * 0.8 * (width/2))) + 1;  // +1 centers better, perhaps due to rendering
    uint16_t ydot = ycenter - (0.5+(sin(angle) * 0.8 * (width/2))) + 1;  // +1 centers better, perhaps due to rendering
    display.fillSmoothCircle(xdot,ydot,dotrblack,TFT_BLACK);
    display.fillSmoothCircle(xdot,ydot,dotrwhite,TFT_WHITE);
  }
}

// Display Climatron main screen
// Display Climatron main screen
void screenMain() {
  int32_t i, me, mt, mm, ws, hs, wl, hl, hc;
  int32_t x0, y0, w, h, mx, my;
  uint8_t warningIndex;
  uint16_t warningColor;

  debugMessage("screenMain() start",1);

  // Update OWM forecast data if appropriate
  if(!OWMForecastRead()) {
    // Failed to fetch forecast from OWM. 
    debugMessage("OWM Forecast - fetch failed!",1); 
    //TODO: What else to do here??  Display question mark??
  }
  // Panel sizing for a 320x240 display. Important to have all these be integer values
  // but also fill up the screen.  Any unallocated pixels will be at the right and bottom
  // edges.
  me = 17;  // left edge margin
  ws = 86;  // width of small panels
  mm = 15;  // middle margin (between panels both horizontally and vertically)
  wl = 187; // width of large panel on top row (for CO2 value)
  mt = 17;  // top edge margin
  hs = 97;  // height of small panels, which is also the height of the large panel
  hl = 145; // height of tall current conditions panel 
  hc = 48;  // height of config button/panel

  // Clear the screen
  display.fillScreen(TFT_BLACK);

  // Temperature and Humidity subpanel (rightmost on the top row)
  display.loadFont(Roboto_Regular_24);
  display.setTextDatum(MC_DATUM);
  x0 = me + wl + mm + (ws/2);   // X coordinate of the center of the panel
  y0 = mt + 36;                 // Y coordinate of the top of the panel
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  display.drawString(String((uint16_t)(totalTemperatureF.getCurrent() + .5))+"°F",x0,y0+66);
  display.setTextColor(TFT_CYAN, TFT_BLACK);
  display.drawString(String((uint16_t)(totalHumidity.getCurrent() + .5))+"%",x0+10,y0+93);
  // Humidity "droplet" symbol
  display.fillSmoothCircle(x0-25,y0+92,7,TFT_CYAN,TFT_BLACK);
  display.fillTriangle(x0-25,y0+82,x0-20,y0+87,x0-30,y0+87,TFT_CYAN);
  // Weather Forecast area -- display current conditions with max/min temperature
  // Draw appropriate weather condidtion icon
  switch(owmSiteForecast.forecastData[0].wxFcst) {
    case FCST_NONE:
      // TODO: How to handle?  Ignore? Question mark??
      break;
    case FCST_CLEAR:
      wxSunnyIcon(x0,y0-4,TFT_BLACK);
      break;
    case FCST_CLOUDY:
      wxCloudyIcon(x0,y0-4,TFT_BLACK);
      break;
    case FCST_PTCLOUDY:
      wxPartlyCloudyIcon(x0,y0-4,TFT_BLACK);
      break;
    case FCST_RAIN:
      wxRainyIcon(x0,y0-4,TFT_BLACK);
      break;
    case FCST_SNOW:
      wxSnowIcon(x0,y0-4,TFT_BLACK);
      break;    
  }
  // Display max/min temperature forecast
  display.loadFont(Roboto_Regular_18);
  display.setTextColor(TFT_WHITE,TFT_BLACK);
  String smaxminf = String(owmSiteForecast.forecastData[i].maxTempF,0) + "°/" +
    String(owmSiteForecast.forecastData[i].minTempF,0) + "°";
  display.drawString(smaxminf,x0,y0+28);
  display.drawLine(x0-16,y0+41,x0+16,y0+41,TFT_CYAN);
  display.loadFont(Roboto_Regular_24);
  // Panel border
  // display.drawSmoothRoundRect(me,mt,8,6,ws,hs,TFT_WHITE);
  display.drawSmoothRoundRect(me+wl+mm,mt,8,6,ws,hl,TFT_WHITE);

  // Config button subpanel
  display.fillRoundRect(me+wl+mm,mt+hl+mm,ws,hc,8,TFT_GREY);  // panel background
  configIcon(x0,mt+hl+mm+(hc/2),TFT_GREY);  // Draw gear symbol
  display.drawSmoothRoundRect(me+wl+mm,mt+hl+mm,8,6,ws,hc,TFT_WHITE);  // panel border

  // Position arcGauges in the second (bottom) row given the panel sizing and layout
  
  // VOC gauge
  x0 = me;
  mx = x0 + (ws/2);
  y0 = mt + hs + mm;
  my = y0 + arcGaugeHeight(ws) + 10;
  warningIndex = vocRange(totalVOCIndex.getCurrent());
  warningColor = kWarningColor[warningIndex];
  display.fillRoundRect(x0,y0,ws,hs,8,warningColor);  // Panel background
  arcGauge(mx,my,ws,warningIndex);  // Gauge
  display.loadFont(Roboto_Regular_24);
  display.setTextDatum(MC_DATUM);
  if((warningIndex == 1) || (warningIndex == 0)) {
    display.setTextColor(TFT_BLACK,warningColor,true);
  }
  else {
    display.setTextColor(TFT_WHITE,warningColor,true);
  }
  display.drawString("VOC",mx,my+14);
  display.drawSmoothRoundRect(x0,y0,8,6,ws,hs,TFT_WHITE);  // Panel border

  // PM2.5 gauge
  // y0 and my don't change (all in the same horizontal row)
  x0 = me + ws + mm;
  mx = x0 + (ws/2);
  warningIndex = pm25Range(totalPM25.getCurrent());
  warningColor = kWarningColor[warningIndex];
  display.fillRoundRect(x0,y0,ws,hs,8,warningColor);  // Panel background
  arcGauge(mx,my,ws,warningIndex);  // Gauge
  display.loadFont(Roboto_Regular_24);
  if((warningIndex == 1) || (warningIndex == 0)) {
    display.setTextColor(TFT_BLACK,warningColor,true);
  }
  else {
    display.setTextColor(TFT_WHITE,warningColor,true);
  }
  display.drawString("PM25",mx,my+14);
  display.drawSmoothRoundRect(x0,y0,8,6,ws,hs,TFT_WHITE);

  /*
  **  OMITTING THE NOX GAUGE
  // NOX gauge
  // y0 and my don't change (all in the same horizontal row)
  x0 = me + (2*ws) + (2*mm);
  mx = x0 + (ws/2);
  warningIndex = noxRange(totalNOxIndex.getCurrent());
  warningColor = kWarningColor[warningIndex];
  display.fillRoundRect(x0,y0,ws,hs,8,warningColor);  // Panel background
  arcGauge(mx,my,ws,warningIndex);  // Gauge
  display.loadFont(Roboto_Regular_24);
  if((warningIndex == 1) || (warningIndex == 0)) {
    display.setTextColor(TFT_BLACK,warningColor,true);
  }
  else {
    display.setTextColor(TFT_WHITE,warningColor,true);
  }
  display.drawString("NOX",mx,my+14);
  display.drawSmoothRoundRect(x0,y0,8,6,ws,hs,TFT_WHITE);
  */

  // Now the wide CO2 panel on the left side of the top row
  warningIndex = co2Range(totalCO2.getCurrent());
  warningColor = kWarningColor[warningIndex];

  // First draw the CO2 subpanel's quality scale. The dimensions of each element
  // are hand-calculated based on the width of the subpanel, which for this layout
  // works out to be (46x18)
  // x0 = me + ws + mm + 1;
  x0 = me + 1;
  y0 = mt + hs - 20;  // panel height of 18 + 2 pixels of panel border thickness
  display.fillRect(x0,y0,46,18,kWarningColor[0]);
  display.fillRect(x0+46,y0,46,18,kWarningColor[1]);
  display.fillRect(x0+92,y0,46,18,kWarningColor[2]);
  display.fillRect(x0+138,y0,46,18,kWarningColor[3]);

  // Add the current value indicator. Horizontal position is calculated based on
  // knowledge of the sizes of the quality scale element as handled above.
  mx = x0 + 23 + (warningIndex * 46);  // Simulate quality value placement for CO2
  display.fillSmoothCircle(mx,y0+8,8,TFT_WHITE);
  display.fillSmoothCircle(mx,y0+8,4,TFT_BLACK);

  // Add twelve vertical rule markings, offset from the left edge by half a marking widtth
  y0 = y0 - 25;  // Above the quality panels by 25 pixels (15 rule height + 10 space)
  for(i=0;i<12;i++) {
    mx = x0 + 13 + (0.5 + (i*wl/13.0));
    display.drawWideLine(mx,y0,mx,y0 + 15, 2, TFT_LIGHTGREY);
  }

  // Add current CO2 value panel, which sits above the quality band
  // it corresponds to, overwriting some of the rule markings. It is 46 pixels wide
  // (same as the quality scale elements) and 24 pixels tall to allow for value display,
  // and with rounded ends of radius 12 (half of the 24 pixel height).
  mx = x0 + (warningIndex * 46);  // Simulate quality value placement for CO2
  display.fillSmoothRoundRect(mx,y0-4,46,24,12,warningColor);
  display.loadFont(Roboto_Regular_18);
  display.setTextDatum(MC_DATUM);
  // Display CO2 values consistent with the quality zone
  if((warningIndex == 1) || (warningIndex == 0)) {
    display.setTextColor(TFT_BLACK,warningColor,true);
  }
  else {
    display.setTextColor(TFT_WHITE,warningColor,true);
  }
  display.drawString(String((uint16_t)(totalCO2.getCurrent()+0.5)),mx+23,y0+8);

  // And the panel's label with quality string
  // x0 = me + ws + mm + 44;
  x0 = me + 44;
  y0 = mt + 16;
  display.loadFont(Roboto_Regular_24);
  display.setTextColor(TFT_WHITE,TFT_BLACK,true);
  display.setTextDatum(TL_DATUM);
  display.drawString("CO2: ", x0, y0);
  display.setTextColor(warningColor,TFT_BLACK,true);
  display.drawString(kWarningLabel[warningIndex],x0+62,y0);

  // And then the CO2 subpanel's border last so it overlays everything.
  // display.drawSmoothRoundRect(me+ws+mm,mt,8,6,wl,hs,TFT_WHITE);
  display.drawSmoothRoundRect(me,mt,8,6,wl,hs,TFT_WHITE);

}

// Draw a wedge-shaped "arc gauge" that can be used to indicate the current quality of 
// an environmental measurement.  Size of the gauge is determined by the width
// parameter, such that the resulting gauge will fill 90% of that width (leaving some
// margin to enhance visual appearance).  The gauge will be positioned with the center
// of the overall arc (wedge) shape at (xcenter,ycenter).  The height of the gauge is
// determined internally, but if needed the arcGaugeHeight() utility function can be
// used to obtain the height for a gauge of any specified width.
void arcGauge(uint16_t xcenter, uint16_t ycenter, uint16_t width, uint16_t quality)
{
  float ax, ay, bx, by, lwidth;
  uint16_t delta;
  double angle;

  // Calculate the radii to use in drawing the meter. The goal is to have it take up
  // 90% of the specified width, taking into account that it's a wedge that's only
  // a fraction of a semicircle.
  angle = 40 * PI / 180.0;   // The side angle of the wedge, measured from horizontal
  const uint16_t arcOuterRadius = 0.5 + ( (0.9 * width)/(2*cos(angle)) );
  const uint16_t arcInnerRadius = 0.5 + (0.4 * arcOuterRadius);
  const uint16_t arcZoneRadius = 0.5 + arcInnerRadius + (0.6 * (arcOuterRadius - arcInnerRadius));

  lwidth = width/200.0;  // Heuristic for unit line width;

  display.drawArc(xcenter,ycenter,arcOuterRadius,arcZoneRadius,205,230, kWarningColor[3],TFT_DARKGREY, true);
  display.drawArc(xcenter,ycenter,arcOuterRadius,arcZoneRadius,130,155, kWarningColor[0],TFT_DARKGREY, true);
  display.drawArc(xcenter,ycenter,arcOuterRadius,arcZoneRadius,180,205, kWarningColor[2],TFT_DARKGREY, true);
  display.drawArc(xcenter,ycenter,arcOuterRadius,arcZoneRadius,155,180, kWarningColor[1],TFT_DARKGREY, true);

  display.drawArc(xcenter,ycenter,arcZoneRadius,arcInnerRadius,130,230, TFT_WHITE,TFT_WHITE, true);

  delta = 0.5 + (2 * lwidth);  // Arc radii are integers
  display.drawSmoothArc(xcenter,ycenter,arcOuterRadius,arcOuterRadius-delta,130,230, TFT_BLACK,TFT_DARKGREY, false);
  display.drawSmoothArc(xcenter,ycenter,arcInnerRadius+delta,arcInnerRadius,130,230, TFT_BLACK,TFT_DARKGREY, false);

  // Draw left edge of the meter outline
  angle = 40 * PI / 180.0;
  ax = xcenter - (0.5 + (cos(angle)*arcOuterRadius)) + 1;
  ay = ycenter - (0.5 + (sin(angle)*arcOuterRadius)) + 1;
  bx = xcenter - (0.5 + (cos(angle)*arcInnerRadius)) - 1;
  by = ycenter - (0.5 + (sin(angle)*arcInnerRadius)) - 1;
  display.drawWideLine(ax,ay,bx,by,(2*lwidth),TFT_BLACK);

  // Draw right edge of the meter outline
  angle = 40 * PI / 180.0;
  ax = xcenter + (0.5 + (cos(angle)*arcOuterRadius)) - 1;
  ay = ycenter - (0.5 + (sin(angle)*arcOuterRadius)) + 1;
  bx = xcenter + (0.5 + (cos(angle)*arcInnerRadius)) + 1;
  by = ycenter - (0.5 + (sin(angle)*arcInnerRadius)) - 1;
  display.drawWideLine(ax,ay,bx,by,(2*lwidth),TFT_BLACK);


  // Add a pointer to the quadrant corresponding to the specified quality value. Confirms
  // that the quality value is in the valid range before drawing.
  if( (quality >= 0) && (quality <= 3)) {
    uint16_t dotrblack = 0.2*(width/2);  // radius of the black ring surrounding the indicator dot
    uint16_t dotrwhite = 0.1*(width/2);   // radius of the white circle inside the surrounding ring
    angle = (52.5 + (quality * 25.0)) * PI / 180.0;  // Convert to radians for cos() and sin() below

    uint16_t pointerRadius = (arcOuterRadius + arcZoneRadius)/2.0;
    ax = xcenter - (0.5 + (cos(angle) * pointerRadius));
    ay = ycenter - (0.5 + (sin(angle) * pointerRadius));
    bx = xcenter;
    by = ycenter - arcInnerRadius + dotrwhite;
    display.drawWedgeLine(ax,ay,bx,by,3*lwidth,(dotrwhite),TFT_BLACK);
    
    display.fillSmoothCircle(xcenter,ycenter-arcInnerRadius+dotrwhite,dotrblack,TFT_BLACK);
    display.fillSmoothCircle(xcenter,ycenter-arcInnerRadius+dotrwhite,dotrwhite,TFT_WHITE);
  }
}

// Convenience function to calculate the height of an arcGauge bounding box for any specified 
// bounding box width. To keep use and placement of the gauge simple, everything about the 
// gauge's geometry is calculated internal to the gauge drawing function based on a specified 
// bounding box width into which the gauge should fit.  The resulting bounding box height is  
// not easy to specify or derive exernally from the drawing function given complex internal 
// calculations.  This function allows determining the height from any specific width to simplify 
// meter placement, as the gauge's (x,y) position needs to be provided in drawing it.
uint16_t arcGaugeHeight(uint16_t width) {
  float angle = 40.0 * PI / 180.0;
  uint16_t height = width/(2.0 * cos(angle));
  return(height);
}

// Similar function for calculating the width of an arcGauge bounding box for any specified 
// bounding box height
uint16_t arcGaugeWidth(uint16_t height) {
  float angle = 40.0 * PI / 180.0;
  uint16_t width = height * 2.0 * cos(angle);
  return(width);
}

// Display a 5-day weather forecast as a screen, using data fetched elsewhere
// from OpenWeatherMap
void screenForecast() {
  uint8_t i;
  uint16_t x0, y0;
  uint32_t bgcolor;
  int cond;

  String wdayname[7] = {"SUN","MON","TUE","WED","THU","FRI","SAT"};

  debugMessage("screenForecast() start",1);

  // Retrieve forecast data from OpenWeatherMap
  if(!OWMForecastRead()) {
    // Unable to fetch forecast from OWM. 
    debugMessage("OWM Forecast - fetch failed!",1); 
    //TODO: What else to do here??
    return;
  }

  // Erase the screen
  display.fillScreen(TFT_BLACK);
  display.setTextColor(TFT_WHITE, TFT_BLACK);  // Adding a background colour erases previous text automatically

  // Draw status bar at the top of the screen
  screenHelperHeaderBar(TFT_WHITE,TFT_DARKGREY,owmSiteForecast.cityName);
  /*
  display.fillRect(0,0,320,30,TFT_DARKGREY);
  display.loadFont(Roboto_Regular_18);
  display.setTextDatum(MC_DATUM);
  display.setTextColor(TFT_WHITE,TFT_DARKGREY,true);
  display.drawString(owmSiteForecast.cityName,160,15);
  */

  x0 = 32;
  for(i=0;i<5;i++,x0+=64) {
    // Day label
    y0 = 45;
    if(i==0) {
      bgcolor = TFT_TODAYBG;
      display.fillRect(0,30,64,240,bgcolor);  // Today's info has a special background color
      wxDay("TODAY",x0,y0,bgcolor);
    }
    else {
      bgcolor = TFT_BLACK;
      wxDay(wdayname[owmSiteForecast.forecastData[i].wday],x0,y0,bgcolor);
    }

    // Add weather condition icon
    y0 = 80;
    switch(owmSiteForecast.forecastData[i].wxFcst) {
      case FCST_NONE:
        // TODO: How to handle?  Ignore? Question mark??
        break;
      case FCST_CLEAR:
        wxSunnyIcon(x0,y0,bgcolor);
        break;
      case FCST_CLOUDY:
        wxCloudyIcon(x0,y0,bgcolor);
        break;
      case FCST_PTCLOUDY:
        wxPartlyCloudyIcon(x0,y0,bgcolor);
        break;
      case FCST_RAIN:
        wxRainyIcon(x0,y0,bgcolor);
        break;
      case FCST_SNOW:
        wxSnowIcon(x0,y0,bgcolor);
        break;    
    }

    // High and Low temperatures for the day
    y0 = 140;
    wxTemperatures(owmSiteForecast.forecastData[i].maxTempF,
      owmSiteForecast.forecastData[i].minTempF,x0,y0,bgcolor);

    // Humidity for the day
    y0 = 200;
    wxHumidity(owmSiteForecast.forecastData[i].humidity,x0,y0,bgcolor);
  }
  debugMessage("screenForecast() end",1);
}

void configIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  display.drawWideLine(x0,y0-8,x0,y0-10,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0,y0+8,x0,y0+10,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0+8,y0,x0+10,y0,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0-8,y0,x0-10,y0,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0+5,y0+5,x0+7,y0+7,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0-5,y0+5,x0-7,y0+7,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0+5,y0-5,x0+7,y0-7,4,TFT_WHITE,bgcolor);
  display.drawWideLine(x0-5,y0-5,x0-7,y0-7,4,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0,y0,7,TFT_WHITE,TFT_WHITE);  // Math says r=8 but r=7 hack offsets smoothing artifacts
  display.fillSmoothCircle(x0,y0,3,bgcolor,TFT_WHITE);
}

// Draw the weather condition icon for "sunny".
void wxSunnyIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  display.fillSmoothCircle(x0,y0,8,TFT_ORANGE,TFT_TODAYBG);
  display.drawWideLine(x0,y0-12,x0,y0-16,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0,y0+12,x0,y0+16,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0+12,y0,x0+16,y0,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0-12,y0,x0-16,y0,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0+9,y0-9,x0+12,y0-12,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0+9,y0+9,x0+12,y0+12,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0-9,y0+9,x0-12,y0+12,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0-9,y0-9,x0-12,y0-12,4,TFT_ORANGE,bgcolor);
}

// Draw the weather condition icon for "cloudy"
void wxCloudyIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  display.fillSmoothCircle(x0,y0-4,10,TFT_CYAN,bgcolor);
  display.fillSmoothCircle(x0-10,y0+2,8,TFT_CYAN,bgcolor);
  display.fillSmoothCircle(x0+10,y0+4,6,TFT_CYAN,bgcolor);
  display.fillRect(x0-10,y0-6,20,17,TFT_CYAN);
}

// Draw the weather condition icon for "rainy" (reusing "cloudy" design)
void wxRainyIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  // Cloud should be same as wxCloudyIcon()
  display.fillSmoothCircle(x0,y0-6,10,TFT_CYAN,bgcolor);
  display.fillSmoothCircle(x0-10,y0,8,TFT_CYAN,bgcolor);
  display.fillSmoothCircle(x0+10,y0+2,6,TFT_CYAN,bgcolor);
  display.fillRect(x0-10,y0-8,20,17,TFT_CYAN);
  // Now draw lines representing rain
  display.drawWideLine(x0-1,y0+12,x0-4,y0+16,4,TFT_CYAN,bgcolor);
  display.drawWideLine(x0-11,y0+12,x0-15,y0+16,4,TFT_CYAN,bgcolor);
  display.drawWideLine(x0+9,y0+12,x0+5,y0+16,4,TFT_CYAN,bgcolor);
}

void wxPartlyCloudyIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  // Render the same sun as used for Sunny weather but obscure part of
  // it with a small cloud
  display.fillSmoothCircle(x0+2 ,y0  ,8,TFT_ORANGE,bgcolor);   // Sun's disc
  display.fillSmoothCircle(x0   ,y0+4,8,TFT_CYAN,TFT_ORANGE);  // Cloud that entirely overlaps sun
  display.fillSmoothCircle(x0-8 ,y0+8,6,TFT_CYAN,bgcolor);     // Left cloud part
  display.fillSmoothCircle(x0+11,y0+9,5,TFT_CYAN,bgcolor);     // Right cloud part
  display.fillRect(x0-6,y0+2,10,13,TFT_CYAN);                  // Cover smoothing on cloud parts
  display.fillRect(x0+4,y0+4,8,11,TFT_CYAN);                   // Cover smoothing on cloud parts

  // Sun's rays, only some of which are visible (not behind the cloud)
  display.drawWideLine(x0+2,y0-12,x0+2,y0-16,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0+14,y0,x0+18,y0,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0-10,y0,x0-14,y0,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0+11,y0-9,x0+13,y0-12,4,TFT_ORANGE,bgcolor);
  display.drawWideLine(x0-7,y0-9,x0-10,y0-12,4,TFT_ORANGE,bgcolor);
}

void wxSnowIcon(uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  // Small, white cloud
  display.fillSmoothCircle(x0   ,y0-9,8,TFT_WHITE,bgcolor);     // Top cloud
  display.fillSmoothCircle(x0-8 ,y0-5,6,TFT_WHITE,bgcolor);     // Left cloud part
  display.fillSmoothCircle(x0+11,y0-4,5,TFT_WHITE,bgcolor);     // Right cloud part
  display.fillRect(x0-6,y0-11,10,13,TFT_WHITE);                  // Cover smoothing on cloud parts
  display.fillRect(x0+4,y0-9 ,8,11,TFT_WHITE);                   // Cover smoothing on cloud parts
  // Add some snow flakes
  // display.fillSmoothCircle(x0+12,y0+9,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0+11,y0+6 ,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0+1 ,y0+6 ,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0-9 ,y0+6 ,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0-14,y0+11,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0-4 ,y0+11,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0+6 ,y0+11,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0+11,y0+16,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0+1 ,y0+16,2,TFT_WHITE,bgcolor);
  display.fillSmoothCircle(x0-9 ,y0+16,2,TFT_WHITE,bgcolor);
}

void wxDay(String label, uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  display.loadFont(Roboto_Bold_12);
  display.setTextDatum(MC_DATUM);
  display.setTextColor(TFT_YELLOW,bgcolor,true);
  display.drawString(label,x0,y0);
}

void wxTemperatures(uint16_t high, uint16_t low, uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  display.loadFont(Roboto_Regular_24);
  display.setTextDatum(MC_DATUM);
  display.drawWideLine(x0-16,y0,x0+16,y0,4,TFT_WHITE,bgcolor);
  display.setTextColor(TFT_WHITE,bgcolor,true);
  display.drawString(String(high)+"°",x0,y0-12);
  display.drawString(String(low)+"°",x0,y0+17);
}

void wxHumidity(uint16_t humidity, uint16_t x0, uint16_t y0, uint32_t bgcolor) {
  // Hollow (layered) indicator
  display.fillSmoothCircle(x0,y0,14,TFT_CYAN,bgcolor);
  display.fillTriangle(x0-10,y0-10,x0,y0-20,x0+10,y0-10,TFT_CYAN);
  display.fillSmoothCircle(x0,y0,12,bgcolor,TFT_CYAN);
  display.fillTriangle(x0-9,y0-9,x0,y0-18,x0+9,y0-9,bgcolor);
  display.loadFont(Roboto_Regular_16);
  display.setTextDatum(MC_DATUM);
  display.setTextColor(TFT_WHITE,bgcolor,true);
  display.drawString(String(humidity),x0,y0+2);
}

enum screenNames mapMainScreenTouch(uint16_t calibratedX, uint16_t calibratedY) {
  if(calibratedX <= 194) { // Left section of screen
    if(calibratedY < 104) {
      // Large CO2 subpanel on top row
      Serial.println("Touch: CO2 subpanel");
      return(sCO2);
    }
    else {
      // Bottom half, which gauge?
      if(calibratedX < 93) {
        Serial.println("Touch: VOC subpanel");
        return(sVOC);
      }
      else {
        Serial.println("Touch: PM2.5 subpanel");
        return(sPM25);
      }
    }
  }
  else {
    // Right section of screen
    if(calibratedY <= 152) {
      Serial.println("Touch: Current conditions subpanel");
      return(sForecast);
    }
    else {
      Serial.println("Touch: Config subpanel");
      return(sConfig);
    }
  }
}