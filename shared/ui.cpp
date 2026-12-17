#include "../assets/type.hpp"
#include "scenes.hpp"
namespace pid {
namespace {
constexpr int tabs[] = {0, 78, 164, 232, 310, 355, 400};
constexpr View destinations[] = {View::Office, View::Terminal, View::Statistics,
                                 View::Scenes, View::Office,   View::Settings};
} // namespace
void Canvas::text(int x, int y, const char *s, Pixel c, int scale, int maxChars) {
  while (*s && maxChars-- > 0) {
    unsigned ch = (uint8_t)*s++;
    if (ch < 32 || ch > 126)
      ch = '?';
    if (!maxChars && *s)
      ch = '~';
    for (int j = 0; j < 5; ++j)
      for (int i = 0; i < 7; i++)
        if (glyphs[ch - 32][j] & (1 << i))
          box(x + j * scale, y + i * scale, scale, scale, c);
    x += 6 * scale;
  }
}
void Canvas::sprite(int x, int y, const char *const *rows, const Pixel *p, bool flip) {
  for (int i = 0; rows[i]; ++i) {
    int width = strlen(rows[i]);
    for (int j = 0; j < width; ++j)
      if (rows[i][j] != '.')
        dot(x + (flip ? width - 1 - j : j), y + i, p[rows[i][j] - 'a']);
  }
}
void duration(char *out, size_t n, uint32_t s) {
  if (s >= 360000)
    snprintf(out, n, "%ud", std::min(9999u, unsigned(s / 86400)));
  else if (s >= 3600)
    snprintf(out, n, "%02uh%02u", unsigned(s / 3600), unsigned(s / 60 % 60));
  else
    snprintf(out, n, "%02u:%02u", unsigned(s / 60), unsigned(s % 60));
}
void App::choose(Scene s) {
  if (s >= Scene::Count)
    return;
  changed |= settings.scene != s;
  settings.scene = s;
  view = View::Office;
  touched = now;
  ++revision;
}
void App::cycle(int step) {
  choose(Scene((sceneIndex(settings.scene) + sceneCount + (step % sceneCount)) % sceneCount));
}
void App::apply(const World &next, uint64_t time) {
  if (next.count < 0 || next.count > Limit)
    return;
  ++revision;
  Motion updated[Limit]{};
  constexpr int Floors = Limit / Seats;
  bool used[Floors][Seats]{}, assigned[Limit]{}, queue[Limit]{};
  uint64_t freeAt[Floors];
  std::fill_n(freeAt, Floors, time);
  int previous[Limit]{};
  const int oldSelected = selected;
  const bool follow = view == View::Details || (settings.scene == Scene::Orbit &&
                                                view == View::Office && selected / Seats == page);
  bool found = false;
  // Reserve returning characters first. A newcomer with the same preferred
  // look must not change an existing character's appearance.
  for (int i = 0; i < next.count; i++) {
    int j = 0;
    while (j < world.count && world.agents[j].id != next.agents[i].id)
      ++j;
    previous[i] = j;
    if (j == world.count)
      continue;
    updated[i] = moves[j];
    if (j / Seats == i / Seats) {
      assigned[i] = true;
      used[i / Seats][moves[j].look] = true;
    }
    if (j == oldSelected) {
      selected = i;
      found = true;
      if (follow)
        page = i / Seats;
    }
  }
  for (int i = 0; i < next.count; i++) {
    int j = previous[i];
    bool returning = j < world.count;
    auto &a = next.agents[i];
    auto &m = updated[i];
    if (!returning)
      m.look = (a.id - 1) % Seats;
    if (!assigned[i]) {
      while (used[i / Seats][m.look])
        m.look = (m.look + 1) % Seats;
      used[i / Seats][m.look] = true;
    }
    bool wasDone = returning && world.agents[j].state == State::Done;
    bool done = a.state == State::Done;
    if (!settings.motion) {
      m.entering = m.leaving = false;
      continue;
    }
    if (done != wasDone || !returning) {
      m.transition = time;
      m.entering = !done;
      m.leaving = done && returning;
      queue[i] = m.entering || m.leaving;
      continue;
    }
    // Keep only walks already in progress. Rebuild unstarted reservations
    // below so that removed sessions cannot leave gaps in the aisle schedule.
    if (!m.entering && !m.leaving)
      continue;
    uint64_t start = m.leaving ? m.finish + 900 : m.arrive;
    if (time >= start + 2400 || (time >= start && i != j)) {
      m.entering = m.leaving = false;
    } else if (time >= start) {
      freeAt[i / Seats] = start + 2400;
    } else
      queue[i] = true;
  }
  for (int pass = 0; pass < 2; pass++) {
    for (int i = 0; i < next.count; i++) {
      if (!queue[i] || int(previous[i] == world.count) != pass)
        continue;
      auto &m = updated[i];
      auto &nextFree = freeAt[i / Seats];
      if (m.leaving) {
        nextFree = std::max(nextFree, m.transition + 900);
        m.finish = nextFree - 900;
      } else
        m.arrive = nextFree;
      nextFree += 2400;
    }
  }
  if (!found) {
    selected = 0;
    if (view == View::Details)
      view = detailReturn;
  }
  memcpy(moves, updated, sizeof(moves));
  const bool hadWork = world.needsDisplay();
  world = next;
  received = now = time;
  online = true;
  page = std::min(page, pages() - 1);
  const bool hasWork = world.needsDisplay();
  if (hasWork || hadWork)
    touched = time;
  if (hasWork && idleClock) {
    // Never send a finger release meant for the clock to a desk below it.
    if (px >= 0)
      px = -2;
    setClockVisible(false);
    view = View::Office;
  }
}
void App::disconnect() {
  ++revision;
  online = false;
  if (world.needsDisplay())
    touched = now;
  world = {};
  std::fill_n(moves, Limit, Motion{});
  page = selected = 0;
  if (view == View::Details)
    view = detailReturn;
}
void App::showDemo(int index, uint64_t time) {
  if (index < 0 || index >= 10)
    return;
  disconnect();
  scenario = index;
  demo = true;
  now = touched = demoStart = time;
  if (index == 8)
    return;
  static const int sizes[] = {0, 1, 3, 6, 3, 3, 1, 4, 0, 10};
  static const char *projects[] = {"lantern", "orbit-cli", "sprout", "pid",    "fern-db",
                                   "minnow",  "cobalt",    "port",   "matrix", "fig"};
  static const char *names[] = {"Pip", "Rue",   "Mochi", "Leo", "Sage",
                                "Kit", "Robin", "Ash",   "Gus", "Mo"};
  static const char *vendors[] = {"Codex", "Claude", "OpenCode", "Cursor"};
  static const char *ops[] = {"Editing", "Review", "Files", "Tests",  "Permission",
                              "Task",    "Task",   "Idle",  "Unknown"};
  World w{};
  w.count = sizes[index];
  for (int i = 0; i < w.count; i++) {
    Agent &a = w.agents[i];
    a.id = i + 1;
    a.state = State(i % 4);
    if ((index == 4 || index == 3) && i == 1)
      a.state = State::Waiting;
    if (index == 5 && i == 2)
      a.state = State::Error;
    if (index == 3 && i == 4)
      a.state = State::Idle;
    if (index == 7 && i > 0)
      a.parent = 1;
    if (a.state == State::Thinking)
      a.inferred = true;
    a.seconds = 50 + ((i * 419 + 687) % 3200);
    strcpy(a.name, names[i]);
    strcpy(a.provider, vendors[index == 7 ? 0 : i % 4]);
    strcpy(a.operation, ops[int(a.state)]);
    strcpy(a.project, projects[i]);
  }
  if (w.count)
    w.stats = {uint32_t(12 + w.count),
               11,
               1,
               14242,
               34872,
               {4, 12, 7, 8, 3, 6, uint32_t(12 + w.count)},
               true};
  apply(w, time);
}
void App::tick(uint64_t time) {
  // A jump to a screenshot timestamp must match stepping through the demo.
  if (demo && scenario == 6 && time >= demoStart + 3600 && world.count &&
      !world.agents[0].final()) {
    now = demoStart + 3600;
    World w = world;
    w.agents[0].seconds = runtime(world.agents[0]);
    w.agents[0].state = State::Done;
    strcpy(w.agents[0].operation, "Task");
    ++w.stats.done;
    apply(w, now);
  }
  now = time;
  for (auto &m : moves) {
    if (m.entering && now >= m.arrive + 2400)
      m.entering = false;
    if (m.leaving && now >= m.finish + 3300)
      m.leaving = false;
  }
  if (!clockVisible && px == -1 && settings.timeout && now >= touched &&
      now - touched >= Settings::minutes[settings.timeout] * 60000u && !world.needsDisplay()) {
    setClockVisible(true);
    idleClock = true;
  }
}
void App::touch(int x, int y, bool down) {
  ++revision;
  if (x < 0 || x >= 2 * W || y < 0 || y >= 2 * H) {
    px = down ? -2 : -1;
    return;
  }
  x /= 2;
  y /= 2;
  touched = now;
  if (down) {
    if (px == -1) {
      px = x;
      py = y;
    }
    return;
  }
  int sx = px, sy = py;
  px = -1;
  if (sx < 0 || x < 0 || x >= W || y < 0 || y >= H)
    return;
  if (clockVisible) {
    if (editMinutes >= 0) {
      if (abs(x - sx) <= 12 && abs(y - sy) <= 12)
        timeTap(x, y);
      return;
    }
    if (abs(x - sx) > 48 && abs(y - sy) < 40)
      cycleClock(x < sx ? 1 : -1);
    else if (abs(x - sx) <= 12 && abs(y - sy) <= 12)
      setClockVisible(false);
    return;
  }
  if (view == View::Office && abs(y - sy) > 42 && abs(x - sx) < 36) {
    cycle(y < sy ? 1 : -1);
    return;
  }
  if (abs(x - sx) > 48 && abs(y - sy) < 40) {
    auto source = view == View::Details ? detailReturn : view;
    if (source <= View::Statistics)
      view = View((int(source) + (x < sx ? 1 : 2)) % 3);
    return;
  }
  if (abs(x - sx) > 12 || abs(y - sy) > 12)
    return;
  if (y >= 214) {
    int tab = 0;
    while (x >= tabs[tab + 1])
      ++tab;
    if (tab == 4)
      setClockVisible(true);
    else
      view = destinations[tab];
    return;
  }
  if (y < 24) {
    if (x < 55)
      diagnostics = !diagnostics;
    else if (x >= 302 && x < 354 && pages() > 1) {
      page = (page + 1) % pages();
      if (view == View::Details)
        view = View::Office;
    }
    return;
  }
  if (view == View::Saver) {
    saverTap(x, y);
    return;
  }
  if (view == View::Scenes) {
    if (x >= 10 && x < 390 && (x < 194 || x >= 206) && y >= 29 && y < 206 && (y < 114 || y >= 121))
      choose(Scene((x >= 200) + 2 * (y >= 121)));
    return;
  }
  if (view == View::Details) {
    view = detailReturn;
    return;
  }
  if (view == View::Settings) {
    int row = (y - 26) / 23;
    if (row == 1) {
      view = View::Saver;
      return;
    }
    if (row >= 0 && row < 6) {
      uint8_t *fields[] = {&settings.brightness, &settings.timeout, &settings.motion,
                           &settings.cast,       &settings.start,   &settings.privacy};
      auto &value = *fields[row];
      value = (value + 1) % Settings::options[row];
      if (row == 2 && !settings.motion)
        for (auto &m : moves)
          m.entering = m.leaving = false;
      changed = true;
    } else if (row == 6) {
      if (demo) {
        demo = false;
        scenario = -1;
        disconnect();
      } else
        showDemo(3, now);
      view = View::Office;
    } else
      diagnostics = !diagnostics;
    return;
  }
  if (view == View::Statistics)
    return;
  if (view == View::Office && settings.scene == Scene::Orbit) {
    int hit = y >= 153 ? page * Seats + x * Seats / W : focus();
    if (hit < world.count) {
      if (hit == focus()) {
        detailReturn = View::Office;
        view = View::Details;
      }
      selected = hit;
    }
    return;
  }
  int i = page * 6 +
          (view == View::Office
               ? (y < (settings.scene == Scene::Garden ? 42 : 70)
                      ? -1
                      : (y >= (settings.scene == Scene::Garden ? 133 : 143) ? 3 : 0) + x / 134)
               : (y < 51 ? -1 : (y - 51) / 27));
  if (i >= page * 6 && i < world.count && i < page * 6 + 6) {
    selected = i;
    detailReturn = view;
    view = View::Details;
  }
}
static void bar(Canvas &c, const App &a) {
  c.box(0, 0, W, 21, ink);
  c.text(9, 2, "pid", paper, 2);
  c.box(47, 14, 7, 2, amber);
  char msg[64];
  int n = 0, w = 0, e = 0, d = 0;
  for (int i = 0; i < a.world.count; i++) {
    auto &s = a.world.agents[i];
    n += s.active();
    w += s.state == State::Waiting;
    e += s.state == State::Error;
    d += s.state == State::Done;
  }
  if (a.online) {
    snprintf(msg, sizeof msg, "%d active", n);
    c.text(68, 7, msg, mint);
    snprintf(msg, sizeof msg, "%d waiting", w);
    c.text(132, 7, msg, w ? amber : faded);
    snprintf(msg, sizeof msg, "%d failed", e);
    c.text(199, 7, msg, e ? red : faded);
    snprintf(msg, sizeof msg, "%d done", d);
    c.text(258, 7, msg, d ? paper : faded);
  } else
    c.text(68, 7, "After hours  /  USB disconnected", faded);
  if (a.pages() > 1) {
    snprintf(msg, sizeof msg, "%d/%d >", a.page + 1, a.pages());
    c.text(306, 7, msg);
  }
  auto tag = a.demo ? "DEMO" : a.online ? "LINK" : "OFF";
  Pixel color = a.demo ? amber : a.online ? mint : faded;
  c.frame(354, 4, 38, 14, color);
  c.text(362, 7, tag, color);
  c.box(0, 214, W, 26, ink);
  c.box(0, 214, W, 1, edge);
  const auto &start = tabs;
  const char *places[] = {"Office", "Lodge", "Garden", "Orbit"};
  const char *labels[] = {
      places[sceneIndex(a.settings.scene)], "Terminal", "Stats", "Scenes", "", ""};
  for (int i = 0; i < 6; i++) {
    bool sel = (i != 4 && destinations[i] == a.view) || (i == 0 && a.view == View::Details) ||
               (i == 5 && a.view == View::Saver);
    int x = (start[i] + start[i + 1]) / 2 - (i >= 4 ? 0 : (16 + int(strlen(labels[i])) * 6) / 2),
        y = 224;
    Pixel p = sel ? amber : faded;
    if (sel) {
      c.box(start[i], 215, start[i + 1] - start[i], 25, rgb(0x362638));
      c.box(start[i] + 4, 214, start[i + 1] - start[i] - 8, 2, p);
    }
    c.text(x + 17, y, labels[i], p);
    if (i == 0) {
      c.frame(x, y - 1, 12, 8, p);
      c.box(x + 5, y + 7, 2, 2, p);
      c.box(x + 2, y + 9, 8, 1, p);
    }
    if (i == 1)
      c.text(x, y, ">_", p);
    if (i == 2)
      for (int k = 0; k < 3; k++)
        c.box(x + k * 4, y + 4 - k * 3, 3, 5 + k * 3, p);
    if (i == 3) {
      c.frame(x, y - 2, 13, 11, p);
      c.box(x + 8, y, 2, 2, p);
      for (int j = 0; j < 9; ++j)
        c.dot(x + 1 + j, y + 3 + abs(j - 4), p);
    }
    if (i == 4) {
      for (int dy = -6; dy <= 6; ++dy) {
        int w = abs(dy) == 6 ? 2 : abs(dy) == 5 ? 4 : abs(dy) >= 3 ? 5 : 6;
        c.dot(x - w, y + 3 + dy, p);
        c.dot(x + w, y + 3 + dy, p);
        if (abs(dy) == 6)
          c.box(x - 2, y + 3 + dy, 5, 1, p);
        if (abs(dy) == 5)
          c.box(x - 4, y + 3 + dy, 9, 1, p);
      }
      c.box(x, y, 1, 4, p);
      c.box(x, y + 3, 4, 1, p);
    }
    if (i == 5)
      for (int k = 0; k < 3; k++) {
        c.box(x - 8, y - 1 + k * 4, 15, 1, p);
        c.box(x - 6 + k % 2 * 7, y - 2 + k * 4, 3, 3, p);
      }
  }
}
void App::draw(Canvas &c) const {
  if (clockVisible) {
    drawClock(c);
    return;
  }
  char buf[96], t[20];
  if (view == View::Office) {
    switch (settings.scene) {
    case Scene::Garden:
      garden(c, *this);
      break;
    case Scene::Orbit:
      orbit(c, *this);
      break;
    default:
      office(c);
      break;
    }
  } else if (view == View::Scenes)
    postcards(c, *this);
  else
    c.box(0, 0, W, H, ink);
  if (view == View::Saver)
    drawSaver(c);
  if (view == View::Terminal) {
    c.text(10, 33, "NAME      PROVIDER   REPOSITORY     OPERATION   STATUS     TIME", mint);
    for (int i = 0; i < 6 && page * 6 + i < world.count; ++i) {
      auto &a = world.agents[page * 6 + i];
      int y = 60 + 27 * i;
      c.box(8, y - 10, 384, 1, rgb(0x314447));
      duration(t, sizeof t, runtime(a));
      c.text(10, y, a.name, mint, 1, 9);
      c.text(70, y, a.provider, mint, 1, 10);
      c.text(136, y, settings.privacy ? "Private" : a.project, mint, 1, 14);
      c.text(226, y, a.operation, mint, 1, 11);
      c.text(298, y, states[int(a.state)], mint);
      c.text(364, y, t, mint);
      if (a.state == State::Waiting)
        c.text(289, y, "!", mint);
      else if (a.inferred)
        c.text(289, y, "~", mint);
    }
    if (!world.count)
      c.text(14, 75, online ? "No sessions" : "Waiting for USB", mint, 2);
  }
  if (view == View::Details) {
    auto &a = world.agents[selected];
    duration(t, sizeof t, runtime(a));
    c.text(16, 39, a.name, paper, 2);
    c.text(260, 39, states[int(a.state)], colors[int(a.state)], 2);
    const char *titles[] = {"Provider", "Repository", "Operation", "Elapsed",
                            "Evidence", "Parent",     "Last event"};
    char parent[22];
    snprintf(parent, sizeof parent, "%016llx", (unsigned long long)a.parent);
    for (int i = 0; i < world.count; i++)
      if (a.parent == world.agents[i].id)
        snprintf(parent, sizeof parent, "%s", world.agents[i].name);
    char quiet[24];
    snprintf(quiet, sizeof quiet, "%llus ago",
             (unsigned long long)(a.quiet + (now - received) / 1000));
    const char *values[] = {
        a.provider, settings.privacy ? "Private" : a.project, a.operation,
        t,          a.inferred ? "Inferred" : "Observed",     a.parent ? parent : "None",
        quiet};
    for (int j = 0; j < 7; j++) {
      c.text(17, 68 + 16 * j, titles[j], faded);
      c.text(114, 68 + 16 * j, values[j]);
    }
    if (a.state == State::Waiting)
      c.text(17, 185, "Needs permission on computer", amber);
    c.text(287, 198, "< Tap to return", mint);
  }
  if (view == View::Statistics) {
    const auto &s = world.stats;
    c.text(14, 33, "Today", paper, 2);
    c.text(85, 40, "UTC", faded);
    const char *titles[] = {"Sessions", "Completed", "Failed", "Active time", "Tokens"};
    unsigned vals[] = {s.sessions, s.done, s.errors, s.active, s.tokens};
    for (int i = 0; i < 5; i++) {
      int y = 67 + i * 28;
      c.text(14, y, titles[i], faded);
      snprintf(buf, sizeof buf, "%u", vals[i]);
      if (i == 3)
        snprintf(buf, sizeof buf, "%uh %um", unsigned(s.active / 3600),
                 unsigned((s.active / 60) % 60));
      c.text(100, y - 3, (!online || (i == 4 && !s.known)) ? "--" : buf, paper, 2);
    }
    c.text(235, 40, "Sessions / last 7 days", mint);
    auto high = *std::max_element(s.history, s.history + 7);
    for (int i = 0; i < 7; i++) {
      int x = 237 + i * 22, h = s.history[i] * 95ull / std::max<uint32_t>(1, high);
      c.box(x, 176 - h, 13, h, i == 6 ? amber : mint);
      snprintf(buf, sizeof buf, "%u", unsigned(s.history[i]));
      c.text(x, 163 - h, online ? buf : "-", paper, 1, 3);
    }
    c.box(234, 176, 157, 1, edge);
    c.text(235, 185, "-6                Today", faded);
  }
  if (view == View::Settings) {
    const char *rows[] = {"Brightness",   "Screen saver",     "Animation", "Character set",
                          "Start screen", "Repository names", "Gift demo", "Diagnostics"};
    const char *brightness[] = {"25%", "50%", "75%", "100%"},

               *motion[] = {"Still", "Gentle", "Full"},
               *screens[] = {sceneNames[sceneIndex(settings.scene)], "Terminal", "Statistics",
                             "Clock"};
    snprintf(buf, sizeof buf, "Cast %u", settings.cast + 1);
    char saver[24];
    if (!settings.timeout)
      strcpy(saver, "Manual");
    else
      snprintf(saver, sizeof saver, "Clock / %d min", Settings::minutes[settings.timeout]);
    const char *opts[] = {brightness[settings.brightness], saver,
                          motion[settings.motion],         buf,
                          screens[settings.start],         settings.privacy ? "Hidden" : "Aliases",
                          demo ? "Stop" : "Start",         diagnostics ? "On" : "Off"};
    for (int i = 0; i < 8; ++i) {
      int y = 34 + 23 * i;
      c.text(18, y, rows[i]);
      c.text(248, y, opts[i], mint);
      c.text(375, y, ">", amber);
      c.box(14, y + 15, 372, 1, edge);
    }
  }
  bar(c, *this);
  if (diagnostics) {
    c.box(3, 21, 394, 26, ink);
    snprintf(buf, sizeof buf, "%u fps  %u us  RAM %u  PSRAM %u", metrics.fps, metrics.us,
             metrics.internal, metrics.psram);
    c.text(9, 23, buf, mint);
    snprintf(buf, sizeof buf, "Largest %u  Queue %u  %s", metrics.largest, metrics.queued,
             online ? "Connected" : "Offline");
    c.text(9, 35, buf, mint);
  }
}
} // namespace pid
