#include <Arduino.h>
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <LittleFS.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <time.h>
#include "constants.h"
#include "calibrate.h"
#include "web_server.h"

typedef uint8_t    pin_t;
typedef uint32_t   ms_t;
typedef float      resistance_t;
typedef float      ppm_t;
typedef String     timestamp_t;

#define SCREEN_WIDTH   128
#define SCREEN_HEIGHT  32
#define OLED_RESET     -1
#define SCREEN_ADDRESS 0x3C

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

const pin_t sensorPin = A0;
resistance_t RZERO = 27.0f;

AsyncResistanceAverager averager;
bool calibrationDone = false;

ms_t lastPPMUpdate       = 0;
const ms_t ppmInterval   = 5000;

ESP8266WebServer server(80);

ppm_t getPPM(resistance_t resistance, resistance_t rzero) {
  if (resistance < 0.0f || rzero <= 0.0f) return -1.0f;
  return PARA * powf((resistance / rzero), -PARB);
}

void saveToCSV(ppm_t ppm, const timestamp_t& ts) {
  File file = LittleFS.open("/co2_log.csv", "a");
  if (file) {
    file.printf("%s,%.2f\n", ts.c_str(), ppm);
    file.close();
  }
}

timestamp_t getTimestamp() {
  time_t now = time(nullptr);
  struct tm* t = gmtime(&now);
  char buf[64];
  snprintf(buf, sizeof(buf), "%04d-%02d-%02dT%02d:%02d:%02dZ",
           t->tm_year + 1900, t->tm_mon + 1, t->tm_mday,
           t->tm_hour, t->tm_min, t->tm_sec);
  return String(buf);
}

void setup() {
  Serial.begin(115200);
  Wire.begin();
  display.begin(SSD1306_SWITCHCAPVCC, SCREEN_ADDRESS);
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println("Calibrating...");
  display.display();

  if (!LittleFS.begin()) {
    display.println("FS Error");
    display.display();
    while (true);
  }

  if (!LittleFS.exists("/co2_log.csv")) {
    File file = LittleFS.open("/co2_log.csv", "w");
    file.println("timestamp,ppm");
    file.close();
  }

  configTime(0, 0, "pool.ntp.org", "time.nist.gov");
  WiFi.softAP("ESP-CO2", "12345678");
  Serial.print("AP IP address: ");
  Serial.println(WiFi.softAPIP());

  setupWebServer(server);
  server.begin();
  averager.begin(sensorPin, 100, 100);
}

void loop() {
  server.handleClient();

  if (!calibrationDone) {
    averager.update();
    if (averager.isFinished()) {
      resistance_t avgR = averager.getAverage();
      resistance_t rz   = calculateRZero(avgR);
      if (rz > 0.0f && rz < 200.0f) {
        RZERO = rz;
        Serial.printf("Calibrated RZERO: %.2f\n", rz);
      }
      calibrationDone = true;
      display.clearDisplay();
      display.setCursor(0, 0);
      display.println("Calibration done");
      display.display();
      lastPPMUpdate = millis();
    }
    return;
  }

  ms_t now = millis();
  if (now - lastPPMUpdate >= ppmInterval) {
    lastPPMUpdate = now;
    resistance_t res = calculateResistance(analogRead(sensorPin));
    ppm_t ppm = getPPM(res, RZERO);
    timestamp_t ts = getTimestamp();
    if (ppm > 0.0f) {
      saveToCSV(ppm, ts);
      Serial.printf("%s CO2 = %.2f ppm\n", ts.c_str(), ppm);
    }
    display.clearDisplay();
    display.setCursor(0, 0);
    display.printf("CO2: %.2f ppm\n", ppm);
    display.display();
  }
}
