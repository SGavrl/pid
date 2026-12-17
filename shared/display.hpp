#pragma once
#include "ui.hpp"
#include <lvgl.h>
namespace pid {
// Owned by the UI task. Allocate the complete object in external RAM on S3.
struct Display {
  Canvas frame, prior;
  lv_disp_drv_t driver;
  lv_disp_draw_buf_t buf;
  lv_color_t strip[800 * 12];
  lv_disp_t *display;
  bool first = true;
  uint64_t last = 0, painted = 0;
  uint32_t revision = 0;
  int level = -1, clockMinute = -2;
  Face clockFace = Face::Count;
  void init(void (*flush)(lv_disp_drv_t *, const lv_area_t *, lv_color_t *));
  bool refresh(const App &);
};
} // namespace pid
