#include "wifi_manager.h"
#include "led.h"
#include "web_handlers.h"

static const uint32_t TRY_MS           = 15000;            // one connection attempt
static const uint8_t  RADIO_RESET_EACH = 4;                // every 4th attempt starts with the radio off
static const uint32_t SETUP_AP_AFTER   = 2 * 60 * 1000UL;  // not connected since boot: open the setup AP
static const uint32_t SETUP_AP_FOR     = 3 * 60 * 1000UL;  // nobody came: restart and try Wi-Fi again
static const uint32_t OFFLINE_RESTART  = 15 * 60 * 1000UL;
static const uint32_t SILENCE_CHECK    = 5 * 60 * 1000UL;

static WiFiEventHandler onLost;
static volatile int     lostReason = 0;

static bool     wasConnected = false;
static bool     everConnected = false;
static uint32_t lostAt = 0, triedAt = 0, apSince = 0, checkedAt = 0;
static uint8_t  tries = 0, silent = 0;

#ifdef WIFI_TEST
// Test build only (-D WIFI_TEST): POST /wifitest?s=40 plays "the network is gone" for 40 s,
// &boot=1 as if the light had just been switched on.
static uint32_t goneUntil = 0;
static void handleWifiTest() {
  server.send(200, "text/plain", "ok");
  delay(200);
  goneUntil = millis() + server.arg("s").toInt() * 1000UL;
  if (server.hasArg("boot")) {
    wasConnected = everConnected = false;
    lostAt = millis();
  }
  WiFi.disconnect();
}
#endif

static void startServer() {
#ifdef WIFI_TEST
  server.on("/wifitest", HTTP_POST, handleWifiTest);
#endif
  server.on("/",        handleConfigPage);
  server.on("/save",    handleSaveConfig);
  server.on("/status",  handleSTATUSJson);
  server.on("/update",  HTTP_GET,  handleOTAPage);
  server.on("/update",  HTTP_POST, handleOTAUploadComplete, handleOTAFileUpload);
  server.on("/log",     handleLogPage);
  server.on("/logdata", handleLogData);
  server.begin();
}

static void openSetupAP() {
  currentMode = MODE_AP_CONFIG;
  apSince     = millis();
  WiFi.disconnect();
  delay(200);
  WiFi.mode(WIFI_AP);
  WiFi.softAP(AP_SSID, AP_PASS);
  addLog("Setup access point: " AP_SSID);
  setAllLEDs(255, 255, 0);
}

static void tryToConnect() {
  triedAt = millis();
  tries++;
  if (tries % RADIO_RESET_EACH == 0) {
    addLog("Wi-Fi: radio reset, attempt " + String(tries));
    WiFi.mode(WIFI_OFF);
    delay(100);
    WiFi.mode(WIFI_STA);
  } else {
    WiFi.disconnect();
  }
  WiFi.setSleepMode(WIFI_NONE_SLEEP);  // mains powered, and it misses fewer packets
#ifdef WIFI_TEST
  if (static_cast<int32_t>(goneUntil - millis()) > 0) {
    WiFi.begin("no-such-network", static_cast<const char*>(config.password));
    return;
  }
#endif
  WiFi.begin(config.ssid, config.password);
}

void beginWiFi() {
  onLost = WiFi.onStationModeDisconnected([](const WiFiEventStationModeDisconnected& e) {
    lostReason = static_cast<int>(e.reason);
  });
  startServer();
  if (strlen(config.ssid) == 0) {
    addLog("No Wi-Fi settings yet");
    openSetupAP();
    return;
  }
  currentMode = MODE_STA_NORMAL;
  lostAt      = millis();
  tryToConnect();
}

/** Connected on paper only: no computer answers and names do not resolve either. */
static void checkSilence() {
  for (uint8_t i = 0; i < hostCount; i++) {
    if (hosts[i].up()) {
      silent    = 0;
      checkedAt = millis();
      return;
    }
  }
  if (millis() - checkedAt < SILENCE_CHECK) return;
  checkedAt = millis();
  IPAddress ip;
  silent = WiFi.hostByName(NTP_SERVER1, ip, 2000) == 1 ? 0 : silent + 1;
  if (silent >= 2) {
    addLog("✗ Wi-Fi is silent, reconnecting");
    silent = 0;
    WiFi.disconnect();
  }
}

void serviceWiFi() {
  if (currentMode == MODE_AP_CONFIG) {
    if (WiFi.softAPgetStationNum() > 0) apSince = millis();  // somebody is setting it up
    if (strlen(config.ssid) > 0 && millis() - apSince >= SETUP_AP_FOR) ESP.restart();
    return;
  }

  if (WiFi.status() == WL_CONNECTED) {
    if (!wasConnected) {
      wasConnected = everConnected = true;
      tries     = 0;
      checkedAt = millis();
      wifiLastOutage = (millis() - lostAt) / 1000;
      addLog("✓ Wi-Fi: " + WiFi.localIP().toString() + " after " + String(wifiLastOutage) + " s");
      configTime(NTP_TIMEZONE, NTP_SERVER1, NTP_SERVER2, NTP_SERVER3);  // goes on by itself
      for (uint8_t i = 0; i < hostCount; i++) hosts[i].nextPoll = millis();
    }
    checkSilence();
    return;
  }

  if (wasConnected) {
    wasConnected = false;
    wifiDrops++;
    lostAt = millis();
    addLog("✗ Wi-Fi lost, reason " + String(lostReason));
    tryToConnect();
    return;
  }
  if (!everConnected && millis() - lostAt >= SETUP_AP_AFTER) {
    addLog("✗ Wi-Fi not found, reason " + String(lostReason));
    openSetupAP();
    return;
  }
  if (millis() - lostAt >= OFFLINE_RESTART) ESP.restart();
  if (millis() - triedAt >= TRY_MS) tryToConnect();
}
