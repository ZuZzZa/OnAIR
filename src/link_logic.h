#pragma once

// When to ask which computer, and what the light shows. No Arduino code here:
// tested on a computer, see test/run_host_test.sh.

#include <stdint.h>
#include <string.h>

static const uint8_t  MAX_HOSTS         = 3;
static const uint8_t  URL_SIZE          = 96;
static const uint32_t POLL_MS           = 3000;   // MuteDeck answers
static const uint32_t POLL_ABSENT_MS    = 15000;  // it has not for a while: laptop asleep or away
static const uint8_t  FAILS_UNTIL_LOST  = 3;

struct Host {
  char     url[URL_SIZE] = "";
  uint8_t  fails      = 0;
  bool     answered   = false;  // at least once since boot
  bool     callActive = false;
  bool     micMuted   = false;
  uint32_t nextPoll   = 0;

  // One missed answer does not switch the light off in the middle of a call.
  bool up() const { return answered && fails < FAILS_UNTIL_LOST; }
};

enum class Show : uint8_t { Idle, CallMicLive, CallMicMuted, Connecting, NoAnswer };

/** "url1, url2" into hosts; returns how many. A URL that does not fit is left out. */
inline uint8_t parseHosts(const char *list, Host *hosts) {
  uint8_t n = 0;
  while (*list != '\0' && n < MAX_HOSTS) {
    list += strspn(list, ", ;\t\r\n");
    const size_t len = strcspn(list, ", ;\t\r\n");
    if (len > 0 && len < URL_SIZE) {
      hosts[n] = Host();
      memcpy(hosts[n].url, list, len);
      hosts[n].url[len] = '\0';
      n++;
    }
    list += len;
  }
  return n;
}

/** The host whose turn has come, longest waiting first, or -1. Works over the wrap of millis(). */
inline int dueHost(const Host *hosts, uint8_t n, uint32_t now) {
  int     best = -1;
  int32_t late = -1;
  for (uint8_t i = 0; i < n; i++) {
    const int32_t d = static_cast<int32_t>(now - hosts[i].nextPoll);
    if (d >= 0 && d > late) {
      late = d;
      best = i;
    }
  }
  return best;
}

inline void hostAnswered(Host &h, bool callActive, bool micMuted, uint32_t now) {
  h.fails      = 0;
  h.answered   = true;
  h.callActive = callActive;
  h.micMuted   = micMuted;
  h.nextPoll   = now + POLL_MS;
}

/** There is no long pause: a laptop that wakes up is found within POLL_ABSENT_MS. */
inline void hostFailed(Host &h, uint32_t now) {
  if (h.fails < 255) h.fails++;
  if (h.fails >= FAILS_UNTIL_LOST) h.callActive = false;
  h.nextPoll = now + (h.fails < FAILS_UNTIL_LOST ? POLL_MS : POLL_ABSENT_MS);
}

/** A call on any computer counts; a live microphone wins over a muted one. */
inline Show whatToShow(const Host *hosts, uint8_t n) {
  bool anyUp = false, trying = false, call = false, live = false;
  for (uint8_t i = 0; i < n; i++) {
    if (hosts[i].up()) {
      anyUp = true;
      if (hosts[i].callActive) {
        call = true;
        live = live || !hosts[i].micMuted;
      }
    } else if (hosts[i].fails < FAILS_UNTIL_LOST) {
      trying = true;
    }
  }
  if (call) return live ? Show::CallMicLive : Show::CallMicMuted;
  if (anyUp) return Show::Idle;
  return trying ? Show::Connecting : Show::NoAnswer;
}
