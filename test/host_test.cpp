// Run: test/run_host_test.sh
#include <cassert>
#include <cstdio>

#include "link_logic.h"

int main() {
  Host h[MAX_HOSTS];
  assert(parseHosts("http://a/1, http://b/2", h) == 2 && !strcmp(h[1].url, "http://b/2"));
  assert(parseHosts("", h) == 0 && parseHosts(" , ", h) == 0);
  assert(parseHosts("a,b,c,d", h) == 3);
  char longUrl[200];
  memset(longUrl, 'x', sizeof longUrl);
  longUrl[199] = '\0';
  assert(parseHosts(longUrl, h) == 0);

  assert(parseHosts("a,b", h) == 2);
  assert(whatToShow(h, 2) == Show::Connecting);
  uint32_t t = 1000;
  assert(dueHost(h, 2, t) == 0);
  hostAnswered(h[0], true, false, t);
  assert(whatToShow(h, 2) == Show::CallMicLive);
  assert(dueHost(h, 2, t) == 1);  // the other one gets its turn
  for (int i = 0; i < 3; i++) hostFailed(h[1], t);
  assert(whatToShow(h, 2) == Show::CallMicLive);  // a missing laptop does not disturb
  assert(dueHost(h, 2, t + 2999) == -1 && dueHost(h, 2, t + 3000) == 0);

  hostFailed(h[0], t);
  hostFailed(h[0], t);
  assert(whatToShow(h, 2) == Show::CallMicLive);  // two misses are forgiven
  hostFailed(h[0], t);
  assert(whatToShow(h, 2) == Show::NoAnswer);
  assert(h[0].nextPoll == t + POLL_ABSENT_MS);
  for (int i = 0; i < 1000; i++) hostFailed(h[0], t);  // away for hours
  hostAnswered(h[0], false, false, t);
  assert(whatToShow(h, 2) == Show::Idle);
  hostAnswered(h[1], true, true, t);
  assert(whatToShow(h, 2) == Show::CallMicMuted);
  hostAnswered(h[0], true, false, t);
  assert(whatToShow(h, 2) == Show::CallMicLive);

  hostAnswered(h[0], false, false, 0xFFFFFF00u);  // millis() wraps after 49 days
  hostAnswered(h[1], false, false, 0xFFFFFF00u);
  assert(dueHost(h, 2, 0xFFFFFFF0u) == -1 && dueHost(h, 2, 0x00000B00u) >= 0);
  assert(whatToShow(h, 0) == Show::NoAnswer);
  puts("host tests ok");
}
