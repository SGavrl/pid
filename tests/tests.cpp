#include "scenes.hpp"
#include <cassert>
#include <cstddef>
using namespace pid;
static void wireTests();
static void exercise();
static void sceneTests();
static void clockTests();
static void idleTests();
static void churnTests();
int main() {
  wireTests();
  exercise();
  sceneTests();
  clockTests();
  idleTests();
  churnTests();
  App a;
  a.showDemo(9, 0);
  assert(a.pages() == 2);
  auto tap = [&](int x, int y) {
    a.touch(x, y, true);
    a.touch(x, y, false);
  };
  tap(640, 17);
  assert(a.page == 1);
  tap(125, 205);
  assert(a.selected == 6 && a.view == View::Details);
  tap(500, 190);
  assert(a.view == View::Office);
  a.touch(700, 200, true);
  a.touch(200, 200, false);
  assert(a.view == View::Terminal);
  tap(740, 456);
  tap(220, 64);
  assert(a.settings.brightness == 0);
  a.showDemo(6, 0);
  a.tick(4000);
  assert(a.world.agents[0].state == State::Done);
  a.disconnect();
  a.syncClock(3600, a.now);
  a.tick(400000);
  assert(a.clockVisible && a.idleClock);
  tap(100, 100);
  assert(!a.clockVisible);
}
#include "protocol.hpp"
#include <string>
int replies = 0;
static void wireTests() {
  static_assert(sizeof(World) < 4096);
  static_assert(sizeof(Canvas) == 192000);
  Receiver r;
  App app;
  auto put = [&](const std::string &s) {
    for (char ch : s)
      r.feed(app, ch, 20, [](const char *) { replies++; });
  };
  std::string h = "PID1|HELLO|snapshot,heartbeat\n",
              b = "PID1|BEGIN|1|1|7|2|1|35|0|0|1|2|3|4|5|6|7\n",
              a = "PID1|A|0123456789abcdef|0000000000000000|Codex|Pip|gift|4|Permission|3|0|0\n",
              e = "PID1|END|1\n";
  put(b + a + e);
  assert(!app.online);
  put(h);
  assert(replies == 1);
  for (auto bad :
       {b + e, b + a + a + e, b + std::string(300, 'a') + "\n" + a + e, b + "PID1|A|bad\n" + e,
        b + a + "PID1|END|2\n",
        b + "PID1|A|0123456789abcdef|0000000000000000|Claude|Pip|/path|8|Task|3|0|0\n" + e}) {
    put(bad);
    assert(!app.online);
  }
  put(b + a + e);
  assert(app.world.count == 1 && app.world.agents[0].state == State::Waiting);
  put("PID1|PING\n");
  assert(replies == 2);
  r.poll(app, 8019);
  assert(app.online);
  r.poll(app, 8020);
  assert(!app.online);
  put(h + b + a + e);
  assert(app.online && app.world.count == 1);
}
static void exercise() {
  static Canvas c;
  App a;
  for (int scenario = 0; scenario < 10; ++scenario) {
    a.showDemo(scenario, 0);
    for (int t = 0; t < 18000; t += 80) {
      a.tick(t);
      for (int k = 0; k < sceneCount; k++) {
        a.settings.scene = Scene(k);
        a.draw(c);
      }
      a.view = View::Scenes;
      a.draw(c);
      a.view = View::Office;
      if (a.pages() > 1)
        a.page = (t / 300) % a.pages();
    }
  }
  a.showDemo(3, 0);
  a.tick(16000);
  World w = a.world;
  for (int i = 0; i < 6; i++)
    w.agents[i].id = i * 6 + 1;
  a.apply(w, 16000);
  for (int i = 0; i < 6; i++)
    for (int j = i + 1; j < 6; j++)
      assert(a.moves[i].look != a.moves[j].look);
  a.settings.privacy = 1;
  a.view = View::Details;
  a.draw(c);
  a.settings.motion = 0;
  a.view = View::Office;
  a.draw(c);
  Settings invalid;
  invalid.motion = 9;
  assert(!invalid.valid());
  a.settings.timeout = 1;
  a.disconnect();
  a.syncClock(3600, a.now);
  a.tick(400000);
  assert(a.clockVisible && a.idleClock);
  a.touch(400, 30, true);
  a.touch(400, 30, false);
  assert(!a.clockVisible);
  Receiver rx;
  unsigned seed = 33;
  for (int i = 0; i < 200000; i++) {
    seed = seed * 1664525u + 1013904223u;
    rx.feed(a, char(seed >> 24), i, [](const char *) {});
  }
  assert(!a.online);
}

static void sceneTests() {
  static_assert(offsetof(Settings, scene) == 6);
  Settings legacy{};
  const unsigned char prefs[6] = {1, 3, 1, 4, 1, 1};
  std::memcpy((unsigned char *)&legacy, prefs, sizeof prefs);
  assert(legacy.valid() && legacy.scene == Scene::Office);
  legacy.scene = Scene::Count;
  assert(!legacy.valid());

  App a;
  a.showDemo(3, 0);
  a.tick(18000);
  auto tap = [&](int x, int y) {
    a.touch(x, y, true);
    a.touch(x, y, false);
  };
  for (int k = 0; k < sceneCount; ++k) {
    tap(600, 450);
    assert(a.view == View::Scenes);
    tap(400, 200);
    assert(a.view == View::Scenes);
    tap(190 + (k % 2) * 400, 120 + (k / 2) * 200);
    assert(a.settings.scene == Scene(k) && a.view == View::Office);
    assert(a.world.count == 6 && a.world.agents[1].state == State::Waiting);
    assert(a.runtime(a.world.agents[1]) == a.world.agents[1].seconds + 18);
    assert(!a.moves[3].entering && a.moves[3].look == 3);
  }
  assert(a.changed);
  a.choose(Scene::Count);
  assert(a.settings.scene == Scene::Orbit);
  tap(200, 360);
  assert(a.focus() == 1 && a.view == View::Office);
  tap(205, 177);
  assert(a.selected == 1 && a.view == View::Details);
  tap(200, 130);
  a.touch(310, 230, true);
  a.touch(310, 104, false);
  assert(a.settings.scene == Scene::Office);
  a.touch(310, 104, true);
  a.touch(310, 230, false);
  assert(a.settings.scene == Scene::Orbit);
  a.cycle(-1);
  tap(630, 325);
  assert(a.settings.scene == Scene::Garden && a.view == View::Details && a.selected == 5);
  a.choose(Scene::Orbit);
  auto w = a.world;
  std::swap(w.agents[0], w.agents[5]);
  a.apply(w, 19000);
  assert(a.focus() == 0 && a.moves[0].look == 5);
  a.showDemo(9, 20000);
  tap(650, 14);
  assert(a.focus() == 6 && a.page == 1);
  tap(710, 366);
  assert(a.focus() == 6);
  tap(465, 360);
  assert(a.focus() == 9);
  tap(465, 360);
  assert(a.selected == 9 && a.view == View::Details);
  a.disconnect();
  tap(200, 193);
  assert(a.view == View::Office && a.settings.scene == Scene::Orbit && !a.world.count);

  static Canvas first, second;
  a.showDemo(6, 0);
  a.tick(8000);
  a.draw(first);
  assert(!a.moves[0].leaving && a.moves[0].finish == 3600);
  a.showDemo(6, 0);
  for (int t = 0; t <= 8000; t += 40)
    a.tick(t);
  a.draw(second);
  assert(!memcmp(&first, &second, sizeof first));
  a.showDemo(3, 21000);
  a.tick(40000);
  a.settings.privacy = 1;
  a.settings.motion = 0;
  for (int k = 0; k < sceneCount; k++) {
    a.choose(Scene(k));
    strcpy(a.world.agents[0].project, "a-name-with-exactly-32-letters!!");
    a.draw(first);
    strcpy(a.world.agents[0].project, "test");
    a.tick(a.now + 200);
    a.draw(second);
    assert(!memcmp(&first, &second, sizeof first));
  }
}

static void clockTests() {
  static_assert(offsetof(Settings, face) == 7);
  Settings migrated{};
  unsigned char oldPrefs[] = {1, 1, 2, 3, 2, 0, 2};
  std::memcpy((unsigned char *)&migrated, oldPrefs, sizeof oldPrefs);
  assert(migrated.valid() && migrated.scene == Scene::Garden && migrated.face == Face::Plain &&
         migrated.timeout == 1);
  migrated.face = Face::Count;
  assert(!migrated.valid());
  Receiver rx;
  App a;
  auto line = [&](const char *p, uint64_t stamp) {
    while (*p)
      rx.feed(a, *p++, stamp, [](const char *) {});
    a.tick(stamp);
  };
  line("PID1|TIME|7200\n", 0);
  assert(a.clockSeconds() == -1);
  line("PID1|HELLO|snapshot,heartbeat\nPID1|TIME|86399\n", 100);
  assert(a.clockSeconds() == 86399);
  line("PID1|TIME|86400\nPID1|TIME|-1\nPID1|TIME|1|2\nPID1|TIME|abc\n", 120);
  assert(a.clockSeconds() == 86399);
  a.tick(1100);
  assert(a.clockSeconds() == 0);
  line("PID1|TIME|3600\n", 2000);
  rx.poll(a, 9100);
  a.tick(9100);
  assert(!rx.linked && a.clockSeconds() == 3607);
  a.tick(86402000);
  assert(a.clockSeconds() == 3600);
  a = App{};
  auto tap = [&](int x, int y) {
    a.touch(x, y, true);
    a.touch(x, y, false);
  };
  a.setClockVisible(true);
  assert(a.clockVisible && a.editMinutes == 0);
  tap(210, 330);
  tap(540, 330);
  assert(a.editMinutes == 1439);
  tap(550, 416);
  assert(a.manualTime && a.editMinutes < 0 && a.clockSeconds() == 86340);
  tap(510, 410);
  assert(!a.clockVisible);
  a.syncClock(3600, 0);
  assert(!a.manualTime && a.clockSeconds() == 3600);
  a.showDemo(3, 0);
  a.tick(16000);
  tap(750, 450);
  tap(63, 117);
  assert(a.view == View::Saver);
  tap(381, 132);
  assert(a.settings.face == Face::Lake);
  assert(a.settings.timeout == 1);
  tap(400, 244);
  assert(a.settings.timeout == 0);
  tap(400, 244);
  assert(a.settings.timeout == 1);
  tap(420, 330);
  assert(a.settings.hour12);
  tap(390, 395);
  assert(a.clockVisible);
  a.touch(690, 240, true);
  a.touch(260, 240, false);
  assert(a.clockVisible && a.settings.face == Face::Sunrise);
  tap(750, 450);
  assert(!a.clockVisible && a.view == View::Saver);
  tap(280, 450);
  assert(a.view == View::Terminal);
  World w = a.world;
  // Keep the current view during work, even without further touch input.
  for (int i = 1; i <= 149; ++i) {
    a.apply(w, 16000 + i * 2000);
    a.tick(16000 + i * 2000);
    assert(!a.clockVisible);
  }
  a.tick(316000);
  assert(!a.clockVisible);
  // An explicitly selected clock remains private even during work.
  tap(662, 455);
  assert(a.clockVisible && !a.idleClock);
  a.syncClock(7 * 3600 + 15 * 60, 316000);
  static Canvas before, after;
  for (int face = 0; face < int(Face::Count); ++face) {
    a.settings.face = Face(face);
    a.diagnostics = true;
    a.demo = true;
    a.apply(w, 316000);
    a.draw(before);
    a.disconnect();
    a.diagnostics = false;
    a.demo = false;
    a.draw(after);
    assert(a.clockVisible && !memcmp(&before, &after, sizeof before));
    a.settings.motion = 0;
    a.draw(before);
    a.tick(316800);
    a.draw(after);
    assert(!memcmp(&before, &after, sizeof before));
    a.settings.motion = 2;
  }
  a.apply(w, 317000);
  assert(a.clockVisible && !a.idleClock);
  tap(210, 130);
  assert(!a.clockVisible && a.view == View::Terminal);
  tap(662, 455);
  assert(a.clockVisible);
  a.tick(317000 + 3600000);
  assert(a.clockVisible && !a.idleClock);
  tap(60, 450);
  assert(a.view == View::Terminal && !a.clockVisible);
  a.settings.start = 3;
  a.startScreen();
  assert(a.clockVisible && a.view == View::Office);
  a.settings.face = Face::Plain;
  a.settings.hour12 = 1;
  a.syncClock(0, a.now);
  a.draw(before);
  a.syncClock(43200, a.now);
  a.draw(after);
  assert(memcmp(&before, &after, sizeof before));
  assert(!memcmp(before.pixels, after.pixels, 170 * sizeof before.pixels[0]));
  a.settings.hour12 = 0;
  a.syncClock(1, a.now);
  a.draw(before);
  a.syncClock(59, a.now);
  a.draw(after);
  assert(!memcmp(&before, &after, sizeof before));
  a.tick(a.now + 1000);
  a.draw(after);
  assert(memcmp(&before, &after, sizeof before));
}

static void idleTests() {
  static_assert(sizeof(Settings) == 10);
  constexpr uint64_t delay = 5 * 60000;
  for (int oldMode : {0, 1}) {
    App a;
    a.settings.lastDelay = oldMode;
    assert(a.settings.valid());
    a.syncClock(36000, 0);
    a.tick(delay - 1);
    assert(!a.clockVisible);
    a.tick(delay);
    assert(a.clockVisible && a.idleClock);
    a.tick(delay * 50);
    assert(a.clockVisible && a.clockSeconds() >= 0);
  }
  for (State state : {State::Working, State::Thinking, State::Reading, State::Testing,
                      State::Waiting, State::Error}) {
    App a;
    a.syncClock(7200, 0);
    World jobs{};
    jobs.count = 7;
    for (int i = 0; i < jobs.count; ++i) {
      jobs.agents[i].id = i + 1;
      jobs.agents[i].state = State::Idle;
    }
    a.apply(jobs, 1000);
    a.tick(delay);
    assert(a.clockVisible && a.idleClock);
    a.touch(120, 205, true);
    jobs.agents[6].state = state;
    a.apply(jobs, delay + 10);
    a.touch(120, 205, false);
    assert(!a.clockVisible && a.view == View::Office);
    a.tick(delay * 10);
    assert(!a.clockVisible);
    // The countdown begins at the end of work, with or without idle heartbeats.
    jobs.agents[6].state = State::Done;
    a.apply(jobs, delay * 10);
    jobs.agents[6].state = State::Unknown;
    a.apply(jobs, delay * 11 - 1);
    a.tick(delay * 11 - 1);
    assert(!a.clockVisible);
    a.tick(delay * 11);
    assert(a.clockVisible && a.idleClock);
  }
  App a;
  a.settings.timeout = 4;
  a.saverTap(40, 120);
  a.tick(delay * 10);
  assert(!a.clockVisible && a.settings.timeout == 0);
  a.saverTap(40, 120);
  assert(a.settings.timeout == 4);
}

static void churnTests() {
  App app;
  auto tap = [&](int x, int y) {
    app.touch(x, y, true);
    app.touch(x, y, false);
  };
  app.showDemo(3, 0);
  World w = app.world;
  for (int i = 1; i < 120; i++) {
    w.agents[5].id += 6;
    app.apply(w, i * 1000);
    app.tick(i * 1000);
    assert(app.moves[5].arrive <= app.now + 5 * 2400);
    if (i >= 12)
      assert(app.moves[5].arrive == app.now);
  }
  app = App{};
  app.showDemo(9, 0);
  app.tick(20000);
  app.page = 1;
  tap(125, 205);
  assert(app.view == View::Details && app.selected == 6);
  w = app.world;
  for (int i = 1; i < w.count; i++)
    w.agents[i - 1] = w.agents[i];
  w.count--;
  app.apply(w, 21000);
  assert(app.page == 0 && app.selected == 5);
  tap(220, 220);
  tap(270, 455);
  tap(90, 119);
  assert(app.view == View::Details);
  tap(220, 220);
  assert(app.view == View::Terminal);
  app = App{};
  app.showDemo(1, 0);
  app.tick(16000);
  w = app.world;
  w.count = 2;
  w.agents[1] = app.world.agents[0];
  w.agents[0].id = 7;
  app.apply(w, 17000);
  assert(app.moves[1].look == 0 && app.moves[0].look != 0);
  app.disconnect();
  for (auto &m : app.moves)
    assert(!m.leaving && !m.entering);
  Receiver rx;
  auto feed = [&](const char *line, int time) {
    while (*line)
      rx.feed(app, *line++, time, [](const char *) {});
    rx.poll(app, time);
  };
  feed("PID1|HELLO|snapshot,heartbeat\n", 0);
  feed("PID1|PING\n", 9000);
  assert(!rx.linked);
  feed("PID1|HELLO|snapshot,heartbeat\n", 9010);
  assert(rx.linked);
  // A page has only one aisle, even while old sessions move between floors.
  app.showDemo(9, 0);
  w = app.world;
  for (int step = 1; step <= 2000; step++) {
    int i = step % 10;
    std::swap(w.agents[i], w.agents[(i * 7 + 3) % 10]);
    w.agents[i].state = State((step / 3) % 9);
    if (step % 8 == 0)
      w.agents[i].id = 200 + step;
    app.apply(w, step * 170);
    app.tick(step * 170);
    for (int page = 0; page < app.pages(); page++) {
      bool used[Seats]{};
      int walking = 0;
      for (int n = page * Seats; n < std::min(w.count, (page + 1) * Seats); n++) {
        const auto &m = app.moves[n];
        assert(!used[m.look]);
        used[m.look] = true;
        assert(!m.entering || !m.leaving);
        if ((m.entering && app.now >= m.arrive) || (m.leaving && app.now >= m.finish + 900))
          ++walking;
      }
      assert(walking <= 1);
    }
  }
}
