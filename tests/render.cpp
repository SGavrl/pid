#include "display.hpp"
#include <cassert>
using namespace pid;
namespace {
Display screen;
App app;
Canvas reference;
Pixel panel[H * 2][W * 2];
unsigned flushes = 0;
void flush(lv_disp_drv_t *d, const lv_area_t *area, lv_color_t *data) {
  assert(area->x1 >= 0 && area->x2 < 2 * W && area->y1 >= 0 && area->y2 < 2 * H);
  ++flushes;
  for (int y = area->y1; y <= area->y2; y++)
    for (int x = area->x1; x <= area->x2; x++)
      panel[y][x] = (data++)->full;
  lv_disp_flush_ready(d);
}
void check(uint64_t time) {
  app.tick(time);
  ++app.revision;
  screen.refresh(app);
  app.draw(reference);
  // Compare the actual LVGL flush, including retained pixels, against a
  // fresh full draw. In particular a clock transition must erase every label.
  int level = app.settings.brightness + 1;
  for (int y = 0; y < 2 * H; y++)
    for (int x = 0; x < 2 * W; x++) {
      auto v = reference.pixels[y / 2][x / 2];
      int r = (v >> 11) * level / 4, g = ((v >> 5) & 63) * level / 4, b = (v & 31) * level / 4;
      if (panel[y][x] != ((r << 11) | (g << 5) | b)) {
        fprintf(stderr,
                "Time %llu painted %llu, (%d,%d), expected %04x got %04x; logical expected %04x "
                "actual %04x\n",
                (unsigned long long)time, (unsigned long long)screen.painted, x, y,
                (r << 11) | (g << 5) | b, panel[y][x], v, screen.frame.pixels[y / 2][x / 2]);
        assert(false);
      }
    }
}
} // namespace
int main() {
  screen.init(flush);
  app.showDemo(9, 0);
  app.syncClock(86398, 0);
  for (int i = 0; i < 384; i++) {
    app.settings.scene = Scene((i / 8) % 4);
    app.settings.brightness = (i / 32) % 4;
    app.settings.privacy = (i / 16) % 2;
    app.page = (i / 24) % 2;
    app.diagnostics = (i % 27 == 0);
    app.view = View(i % 7);
    if (i % 8 == 0) {
      app.settings.face = Face((i / 8) % 3);
      app.setClockVisible(true);
    }
    if (i % 8 == 3)
      app.setClockVisible(false);
    check(i * 320);
  }
  app.settings.face = Face::Plain;
  app.setClockVisible(true);
  app.syncClock(12300, 162000);
  check(162000);
  auto old = flushes;
  for (int i = 1; i < 60; i++) {
    auto w = app.world;
    w.agents[0].state = State(i % 9);
    app.apply(w, 162000 + i * 1000);
    screen.refresh(app);
    assert(flushes == old);
  }
  check(222000);
  assert(flushes > old);
}
