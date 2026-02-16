#pragma once
#include <ESP8266WebServer.h>
#include <LittleFS.h>

typedef ESP8266WebServer WebServer_t;
typedef File File_t;
typedef String json_t;

void sendCorsHeaders(WebServer_t& server) {
  server.sendHeader("Access-Control-Allow-Origin", "*");
  server.sendHeader("Access-Control-Allow-Methods", "GET, POST, DELETE, OPTIONS");
  server.sendHeader("Access-Control-Allow-Headers", "Content-Type");
}

void handleOptions(WebServer_t& server) {
  sendCorsHeaders(server);
  server.send(204);
}

void handleGetData(WebServer_t& server) {
  if (!LittleFS.exists("/co2_log.csv")) {
    sendCorsHeaders(server);
    server.send(404, "application/json", "{\"error\":\"File not found\"}");
    return;
  }

  File_t file = LittleFS.open("/co2_log.csv", "r");
  if (!file) {
    sendCorsHeaders(server);
    server.send(500, "application/json", "{\"error\":\"Read error\"}");
    return;
  }

  json_t json = "[";
  bool first = true;

  while (file.available()) {
    String line = file.readStringUntil('\n');
    line.trim();
    if (line.length() == 0 || line.startsWith("timestamp")) continue;

    int sep = line.indexOf(',');
    String ts = line.substring(0, sep);
    String ppm = line.substring(sep + 1);

    if (!first) json += ",";
    json += "{\"timestamp\":\"" + ts + "\",\"ppm\":" + ppm + "}";
    first = false;
  }
  json += "]";

  file.close();
  sendCorsHeaders(server);
  server.send(200, "application/json", json);
}

void handleClearData(WebServer_t& server) {
  File_t file = LittleFS.open("/co2_log.csv", "w");
  if (file) {
    file.println("timestamp,ppm");
    file.close();
    sendCorsHeaders(server);
    server.send(200, "application/json", "{\"status\":\"cleared\"}");
  } else {
    sendCorsHeaders(server);
    server.send(500, "application/json", "{\"error\":\"Failed to clear\"}");
  }
}

void setupWebServer(WebServer_t& server) {
  server.on("/api/data", HTTP_GET, [&]() { handleGetData(server); });
  server.on("/api/data", HTTP_DELETE, [&]() { handleClearData(server); });
  server.on("/api/data", HTTP_OPTIONS, [&]() { handleOptions(server); });

  server.onNotFound([&]() {
    if (server.method() == HTTP_OPTIONS) handleOptions(server);
    else {
      sendCorsHeaders(server);
      server.send(404, "application/json", "{\"error\":\"Not found\"}");
    }
  });
}
