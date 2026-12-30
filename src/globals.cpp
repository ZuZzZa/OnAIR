#include "globals.h"

// ============== SHARED OBJECTS ==============

Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
ESP8266WebServer  server(80);

// ============== SHARED STATE ==============

Config   config;
Schedule schedule;

int      currentMode   = MODE_UNKNOWN;
Host     hosts[MAX_HOSTS];
uint8_t  hostCount      = 0;
LEDMode  lastLEDMode   = LED_OFF;
LEDMode  currentLEDMode = LED_OFF;

uint32_t wifiDrops      = 0;
uint32_t wifiLastOutage = 0;

bool isOTAInProgress     = false;

LogEntry eventLog[LOG_ENTRIES];
int      logHead  = 0;
int      logCount = 0;

// ============== EVENT LOG ==============

void addLog(const String& msg) {
  Serial.println(msg);
  eventLog[logHead].ts = millis();
  strncpy(eventLog[logHead].text, msg.c_str(), LOG_MAX_LEN - 1);
  eventLog[logHead].text[LOG_MAX_LEN - 1] = '\0';
  logHead = (logHead + 1) % LOG_ENTRIES;
  if (logCount < LOG_ENTRIES) logCount++;
}
