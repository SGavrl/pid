#pragma once
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace pid {
using Pixel = uint16_t;
constexpr int W = 400, H = 240, Seats = 6, Limit = 24;
constexpr Pixel rgb(uint32_t c) {
  return ((c >> 8) & 0xf800) | ((c >> 5) & 0x7e0) | ((c >> 3) & 31);
}
constexpr Pixel ink = rgb(0x161324), paper = rgb(0xffebc9), mint = rgb(0x83efc5),
                amber = rgb(0xffbc55), red = rgb(0xff786b), lilac = rgb(0xc1a8ff),
                faded = rgb(0xb0a3af), edge = rgb(0x493749);
struct Canvas {
  Pixel pixels[H][W];
  void dot(int x, int y, Pixel c) {
    if (unsigned(x) < W && unsigned(y) < H)
      pixels[y][x] = c;
  }
  void box(int x, int y, int w, int h, Pixel c) {
    int a = std::max(0, x), b = std::min(W, x + w);
    if (b > a)
      for (int i = std::max(0, y); i < std::min(H, y + h); i++)
        std::fill(pixels[i] + a, pixels[i] + b, c);
  }
  void frame(int x, int y, int w, int h, Pixel c) {
    box(x, y, w, 1, c);
    box(x, y + h - 1, w, 1, c);
    box(x, y, 1, h, c);
    box(x + w - 1, y, 1, h, c);
  }
  void text(int x, int y, const char *, Pixel c = paper, int scale = 1, int maxChars = 66);
  void sprite(int x, int y, const char *const *rows, const Pixel *palette, bool flip = false);
};
enum class State : uint8_t {
  Working,
  Thinking,
  Reading,
  Testing,
  Waiting,
  Error,
  Done,
  Idle,
  Unknown
};
constexpr const char *states[] = {"Working", "Thinking", "Reading", "Testing", "Waiting",
                                  "Error",   "Done",     "Idle",    "Unknown"};
constexpr Pixel colors[] = {mint, lilac,         rgb(0x8bd8ff), rgb(0xa3ed87), amber,
                            red,  rgb(0x94dbff), faded,         faded};
struct Agent {
  uint64_t id{}, parent{};
  uint32_t seconds{}, quiet{};
  State state{};
  bool inferred{};
  char name[17]{}, provider[13]{}, project[33]{}, operation[17]{};
  bool active() const { return state <= State::Testing; }
  bool final() const { return state == State::Error || state == State::Done; }
};
struct Stats {
  uint32_t sessions{}, done{}, errors{}, active{}, tokens{}, history[7]{};
  bool known{};
};
struct World {
  Agent agents[Limit]{};
  Stats stats{};
  int count{};
  bool needsDisplay() const {
    for (int i = 0; i < count; ++i) {
      auto &a = agents[i];
      if (a.active() || a.state == State::Waiting || a.state == State::Error)
        return true;
    }
    return false;
  }
};
enum class Scene : uint8_t { Office, Lodge, Garden, Orbit, Count };
enum class Face : uint8_t { Plain, Lake, Sunrise, Count };
constexpr const char *faceKeys[] = {"plain", "lake", "sunrise"};
constexpr const char *faceNames[] = {"Plain", "Moon Lake", "Sunrise"};
static_assert(sizeof(faceNames) / sizeof(*faceNames) == int(Face::Count));
static_assert(sizeof(faceKeys) / sizeof(*faceKeys) == int(Face::Count));
struct Settings {
  uint8_t brightness = 3, timeout = 1, motion = 2, cast = 0, start = 0, privacy = 0;
  Scene scene = Scene::Office;
  Face face = Face::Plain;
  // Former sleep/clock flag (0 or 1). Both legacy values select five
  // minutes when the timer is re-enabled. The stored layout is unchanged.
  uint8_t hour12 = 0, lastDelay = 1;
  // Preserve the first four delay indices from the original NVS layout.
  static constexpr int minutes[] = {0, 5, 15, 30, 1, 60};
  static constexpr int options[] = {4, 6, 3, 6, 4, 2};
  bool valid() const {
    return brightness < 4 && timeout < 6 && motion < 3 && cast < 6 && start < 4 && privacy < 2 &&
           scene < Scene::Count && face < Face::Count && lastDelay < 6 && hour12 < 2;
  }
};
enum class View { Office, Terminal, Statistics, Settings, Details, Scenes, Saver };
struct Motion {
  uint8_t look{};
  // Walkers queue for the aisle. Mascots can appear on independent islands.
  uint64_t arrive{}, finish{}, transition{};
  bool entering{}, leaving{};
};
struct Metrics {
  unsigned fps{}, us{}, internal{}, psram{}, largest{}, queued{};
};
struct App {
  World world{};
  Settings settings{};
  Metrics metrics{};
  Motion moves[Limit]{};
  View view = View::Office, detailReturn = View::Office;
  int page = 0, selected = 0, scenario = -1;
  bool online = false, demo = false, diagnostics = false, changed = false;
  bool clockVisible = false, idleClock = false, manualTime = false;
  uint32_t revision = 0;
  int localSeconds = -1, editMinutes = -1;
  uint64_t syncedAt = 0;
  void syncClock(int seconds, uint64_t stamp);
  int clockSeconds() const;
  void setClockVisible(bool visible);
  void startScreen();
  void cycleClock(int step);
  void timeTap(int x, int y);
  void saverTap(int x, int y);
  void drawClock(Canvas &) const;
  void drawSaver(Canvas &) const;
  uint64_t now = 0, received = 0, touched = 0, demoStart = 0;
  int px = -1, py = 0;
  int focus() const {
    return selected / Seats == page && selected < world.count ? selected : page * Seats;
  }
  void choose(Scene s);
  void cycle(int step);
  void apply(const World &, uint64_t time);
  void disconnect();
  void showDemo(int index, uint64_t time);
  void tick(uint64_t time);
  void touch(int x, int y, bool down);
  void draw(Canvas &) const;
  void office(Canvas &) const;
  uint32_t runtime(const Agent &a) const {
    return uint32_t(std::min<uint64_t>(UINT32_MAX, uint64_t(a.seconds) +
                                                       (a.final() ? 0 : (now - received) / 1000)));
  }
  int pages() const { return std::max(1, (world.count + 5) / 6); }
  uint64_t anim() const { return settings.motion == 0 ? 0 : now / (settings.motion == 1 ? 2 : 1); }
};
constexpr const char *scenarios[] = {"empty",      "one",     "three",      "six",
                                     "permission", "failure", "completion", "subagent",
                                     "disconnect", "overflow"};
void duration(char *out, size_t len, uint32_t seconds);
} // namespace pid
