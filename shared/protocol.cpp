#include "protocol.hpp"
namespace pid {
namespace {
bool num(const char *s, uint32_t &n) {
  n = 0;
  if (!*s)
    return false;
  for (; *s; s++) {
    if (*s < '0' || *s > '9' || n > (UINT32_MAX - unsigned(*s - '0')) / 10)
      return false;
    n = n * 10 + (*s - '0');
  }
  return true;
}
bool id(const char *s, uint64_t &n) {
  n = 0;
  if (strlen(s) != 16)
    return false;
  for (; *s; s++) {
    int k = *s >= '0' && *s <= '9' ? *s - '0' : *s >= 'a' && *s <= 'f' ? *s - 'a' + 10 : -1;
    if (k < 0)
      return false;
    n = n * 16 + k;
  }
  return true;
}
template <size_t N> bool label(char (&dest)[N], const char *s) {
  if (!*s || strlen(s) >= N)
    return false;
  for (auto p = s; *p; p++)
    if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
          strchr(" _.-?", *p)))
      return false;
  strcpy(dest, s);
  return true;
}
} // namespace
void Receiver::poll(App &a, uint64_t now) {
  if (linked && now - seen >= 8000) {
    linked = pending = dropping = false;
    pos = 0;
    if (!a.demo)
      a.disconnect();
  }
}
void Receiver::feed(App &a, char ch, uint64_t now, void (*send)(const char *)) {
  if (linked && now - seen >= 8000)
    poll(a, now);
  if (ch == '\n') {
    data[pos] = 0;
    if (dropping || !parse(a, now, send))
      pending = false;
    pos = 0;
    dropping = false;
  } else if (pos == 240 || ch < ' ' || ch > '~')
    dropping = true;
  else
    data[pos++] = ch;
}
bool Receiver::parse(App &a, uint64_t now, void (*send)(const char *)) {
  if (!strcmp(data, "PID1|HELLO|snapshot,heartbeat")) {
    linked = true;
    pending = false;
    last = 0;
    seen = now;
    send(identity);
    return true;
  }
  if (!linked)
    return false;
  if (!strcmp(data, "PID1|PING")) {
    seen = now;
    send("PID1|PONG\n");
    return true;
  }
  char *f[18] = {data};
  int n = 1;
  for (char *p = data; *p; p++)
    if (*p == '|') {
      if (n == 18)
        return false;
      *p = 0;
      f[n++] = p + 1;
    }
  if (n < 3 || strcmp(f[0], "PID1"))
    return false;
  if (!strcmp(f[1], "TIME") && n == 3 && !pending) {
    uint32_t seconds;
    if (!num(f[2], seconds) || seconds >= 86400)
      return false;
    a.syncClock(int(seconds), now);
    return true;
  }
  if (!strcmp(f[1], "BEGIN") && n == 17) {
    staging = {};
    auto &t = staging.stats;
    uint32_t count, known;
    if (!num(f[2], seq) || seq <= last || !num(f[3], count) || count > Limit ||
        !num(f[4], t.sessions) || !num(f[5], t.done) || !num(f[6], t.errors) ||
        !num(f[7], t.active) || !num(f[8], t.tokens) || !num(f[9], known) || known > 1)
      return false;
    t.known = known;
    for (int j = 0; j < 7; ++j)
      if (!num(f[10 + j], t.history[j]))
        return false;
    expected = count;
    return pending = true;
  }
  if (!pending)
    return false;
  if (!strcmp(f[1], "A") && n == 12 && unsigned(staging.count) < expected) {
    Agent &v = staging.agents[staging.count];
    uint32_t s, i;
    if (!id(f[2], v.id) || !v.id || !id(f[3], v.parent) || v.id == v.parent ||
        !label(v.provider, f[4]) || !label(v.name, f[5]) || !label(v.project, f[6]) ||
        !num(f[7], s) || s > 8 || !label(v.operation, f[8]) || !num(f[9], v.seconds) ||
        !num(f[10], v.quiet) || !num(f[11], i) || i > 1)
      return false;
    for (int j = 0; j < staging.count; ++j)
      if (staging.agents[j].id == v.id)
        return false;
    v.state = State(s);
    v.inferred = i;
    ++staging.count;
    return true;
  }
  uint32_t end;
  if (!strcmp(f[1], "END") && n == 3 && num(f[2], end) && end == seq &&
      unsigned(staging.count) == expected) {
    pending = false;
    last = end;
    seen = now;
    if (!a.demo)
      a.apply(staging, now);
    return true;
  }
  return false;
}
} // namespace pid
