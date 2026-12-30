#include "api.h"

void beginApi() {
  hostCount = parseHosts(config.apiUrl, hosts);
  addLog("Computers to ask: " + String(hostCount));
}

/** "10.0.0.5:3491" out of the URL, for the log. */
static String shortName(const Host& h) {
  String s = h.url;
  s.replace("http://", "");
  const int slash = s.indexOf('/');
  return slash > 0 ? s.substring(0, slash) : s;
}

/** Empty string when it went well, otherwise what went wrong. */
static String ask(Host& h) {
  WiFiClient client;  // a new one every time: a shared one could stay stuck on a dead connection
  HTTPClient http;
  http.setReuse(false);
  http.setTimeout(API_TIMEOUT_MS);
  if (!http.begin(client, h.url)) return "bad address";

  const int code = http.GET();
  if (code != 200) {
    http.end();
    return code < 0 ? HTTPClient::errorToString(code) : "HTTP " + String(code);
  }
  StaticJsonDocument<768> doc;
  const DeserializationError error = deserializeJson(doc, http.getString());
  http.end();
  if (error || !doc.containsKey("call")) return "not MuteDeck";

  const bool call  = doc["call"].as<String>() == "active";
  const bool muted = doc["mute"].as<String>() != "inactive";
  if (h.answered && h.callActive != call) {
    addLog(String(call ? "Call started: " : "Call ended: ") + shortName(h));
  }
  hostAnswered(h, call, muted, millis());
  return "";
}

void serviceApi() {
  const int i = dueHost(hosts, hostCount, millis());
  if (i < 0) return;
  Host&      h     = hosts[i];
  const bool wasUp = h.up();

  const String error = ask(h);
  if (error == "") {
    if (!wasUp) addLog("✓ MuteDeck answers: " + shortName(h));
    return;
  }
  hostFailed(h, millis());
  // Once per outage, or the log would hold nothing else.
  if (h.fails == FAILS_UNTIL_LOST) addLog("✗ No answer: " + shortName(h) + ", " + error);
}
