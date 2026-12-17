#include "display.hpp"
namespace pid {
static void paint(lv_event_t *event) {
  auto &screen = *static_cast<Display *>(lv_event_get_user_data(event));
  auto ctx = lv_event_get_draw_ctx(event);
  const auto &area = *ctx->buf_area;
  const auto &clip = *ctx->clip_area;
  int width = lv_area_get_width(&area);
  auto dst = static_cast<lv_color_t *>(ctx->buf);
  for (int y = clip.y1; y <= clip.y2; ++y) {
    auto row = dst + (y - area.y1) * width;
    for (int x = clip.x1; x <= clip.x2; ++x) {
      Pixel p = screen.frame.pixels[y / 2][x / 2];
      if (screen.level < 3) {
        unsigned k = screen.level + 1;
        p = ((((p & 0xf81f) * k) >> 2) & 0xf81f) | ((((p & 0x07e0) * k) >> 2) & 0x07e0);
      }
      row[x - area.x1].full = p;
    }
  }
}
void Display::init(void (*flush)(lv_disp_drv_t *, const lv_area_t *, lv_color_t *)) {
  lv_init();
  lv_disp_draw_buf_init(&buf, strip, nullptr, 800 * 12);
  lv_disp_drv_init(&driver);
  driver.hor_res = 800;
  driver.ver_res = 480;
  driver.draw_buf = &buf;
  driver.flush_cb = flush;
  display = lv_disp_drv_register(&driver);
  lv_obj_remove_style_all(lv_scr_act());
  lv_obj_add_event_cb(lv_scr_act(), paint, LV_EVENT_DRAW_MAIN, this);
}
bool Display::refresh(const App &app) {
  lv_tick_inc(uint32_t(app.now - last));
  last = app.now;
  if (app.sleeping)
    return false;
  // Most poses last several frames. Only walk cycles need the full 25 Hz.
  bool moving = false;
  for (const auto &motion : app.moves)
    moving |= motion.entering || motion.leaving;
  unsigned interval =
      moving || app.diagnostics                                                       ? 40
      : (app.view == View::Office || app.view == View::Scenes) && app.settings.motion ? 120
                                                                                      : 1000;
  // Agent updates must never change the clock frame or force an extra paint.
  const int seconds = app.clockSeconds();
  const int minute =
      app.editMinutes >= 0 ? -3 - app.editMinutes : (seconds < 0 ? -1 : seconds / 60);
  bool repaint = app.revision != revision || app.now / interval != painted / interval;
  if (app.clockVisible) {
    bool animated = app.settings.motion && app.settings.face != Face::Plain;
    repaint = clockFace != app.settings.face || clockMinute != minute ||
              (animated && app.now / 320 != painted / 320);
  } else if (clockMinute != -2)
    repaint = true;
  if (!first && !repaint && level == app.settings.brightness)
    return false;
  clockFace = app.settings.face;
  clockMinute = app.clockVisible ? minute : -2;
  painted = app.now;
  revision = app.revision;
  app.draw(frame);
  bool dirty = first || level != app.settings.brightness;
  level = app.settings.brightness;
  if (dirty) {
    lv_obj_invalidate(lv_scr_act());
    prior = frame;
    first = false;
  } else {
    // One bounding span per 12 logical rows caps LVGL invalidations at 20.
    for (int y = 0; y < H; y += 12) {
      int lo = W, hi = -1;
      for (int r = y; r < y + 12; ++r) {
        auto src = frame.pixels[r], old = prior.pixels[r];
        if (!memcmp(src, old, W * 2))
          continue;
        int a = 0, b = W - 1;
        while (src[a] == old[a])
          ++a;
        while (src[b] == old[b])
          --b;
        lo = std::min(a, lo);
        hi = std::max(b, hi);
        memcpy(old + a, src + a, (b - a + 1) * 2);
      }
      if (hi >= lo) {
        lv_area_t rect = {lv_coord_t(lo * 2), lv_coord_t(y * 2), lv_coord_t(hi * 2 + 1),
                          lv_coord_t(y * 2 + 23)};
        lv_obj_invalidate_area(lv_scr_act(), &rect);
        dirty = true;
      }
    }
  }
  if (dirty)
    lv_refr_now(display);
  return dirty;
}
} // namespace pid
