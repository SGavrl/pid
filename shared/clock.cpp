#include "ui.hpp"
#include <cstdlib>

namespace pid {
void App::syncClock(int seconds, uint64_t stamp) {
  if (seconds < 0 || seconds >= 86400)
    return;
  if (editMinutes >= 0) {
    // A time packet can arrive while the user is holding a setup button.
    if (px >= 0)
      px = -2;
    ++revision;
  }
  editMinutes = -1;
  manualTime = false;
  localSeconds = seconds;
  syncedAt = stamp;
}
int App::clockSeconds() const {
  if (localSeconds < 0)
    return -1;
  uint64_t elapsed = now < syncedAt ? 0 : (now - syncedAt) / 1000;
  return int((localSeconds + elapsed) % 86400);
}
void App::setClockVisible(bool visible) {
  clockVisible = visible;
  editMinutes = visible && localSeconds < 0 ? 0 : -1;
  sleeping = false;
  touched = now;
  ++revision;
}
void App::cycleClock(int step) {
  constexpr int total = int(Face::Count);
  settings.face = Face((int(settings.face) + total + step % total) % total);
  changed = true;
  touched = now;
  ++revision;
}
void App::startScreen() {
  view = settings.start == 3 ? View::Office : View(settings.start);
  setClockVisible(settings.start == 3);
}

namespace {
// Seven by eleven, with a uniform two-pixel stroke. The last glyph is the
// unsynchronised dash. All four positions have the same advance.
constexpr uint8_t numerals[][11] = {{62, 127, 99, 99, 99, 99, 99, 99, 99, 127, 62},
                                    {12, 28, 60, 12, 12, 12, 12, 12, 12, 63, 63},
                                    {62, 127, 99, 3, 7, 14, 28, 56, 112, 127, 127},
                                    {126, 127, 3, 3, 30, 30, 3, 3, 3, 127, 126},
                                    {6, 14, 30, 54, 102, 102, 127, 127, 6, 6, 6},
                                    {127, 127, 96, 96, 126, 127, 3, 3, 99, 127, 62},
                                    {30, 62, 112, 96, 126, 127, 99, 99, 99, 127, 62},
                                    {127, 127, 3, 7, 6, 14, 12, 28, 24, 24, 24},
                                    {62, 127, 99, 99, 62, 62, 99, 99, 99, 127, 62},
                                    {62, 127, 99, 99, 99, 127, 63, 3, 7, 62, 60},
                                    {0, 0, 0, 0, 0, 62, 62, 0, 0, 0, 0}};
constexpr Pixel midnight = rgb(0x101124), sky = rgb(0x252044), violet = rgb(0x504082),
                orchid = rgb(0x9576b7), mist = rgb(0xc599b8), lake = rgb(0x38386a),
                moon = rgb(0xffefd3), wave = rgb(0x8278b2), spruce = rgb(0x191b3a),
                apricot = rgb(0xffb379), peach = rgb(0xffd19a), coral = rgb(0xe97765),
                wine = rgb(0x793f58), slate = rgb(0x422e4c);
unsigned noise(unsigned i) {
  i ^= i >> 16;
  i *= 0x7feb352du;
  i ^= i >> 15;
  return i * 0x846ca68bu;
}
// The setting thumbnails use the same pixel layers at quarter size, without
// allocating another framebuffer or drawing anything outside their bounds.
struct Art {
  Canvas &c;
  int x, y, div;
  void box(int u, int v, int w, int h, Pixel p) const {
    int l = std::max(0, u), t = std::max(0, v), r = std::min(W, u + w), b = std::min(H, v + h);
    if (l < r && t < b)
      c.box(x + l / div, y + t / div, (r - 1) / div - l / div + 1, (b - 1) / div - t / div + 1, p);
  }
  void sun(int u, int v, int radius, Pixel p) const {
    int w = radius;
    for (int j = 0; j <= radius; j++) {
      while (w * w + j * j > radius * radius)
        --w;
      box(u - w, v - j, w * 2 + 1, 1, p);
      box(u - w, v + j, w * 2 + 1, 1, p);
    }
  }
};
void fir(Art a, int x, int y, int h, Pixel body, Pixel tip) {
  a.box(x - 1, y - h, 3, h, body);
  for (int k = 0; k < 5; k++) {
    int top = y - h + k * h / 6, n = (k + 6) * h / 38;
    for (int j = 0; j <= n; j++) {
      int w = (j * 3 + 1) / 5;
      a.box(x - w, top + j, 2 * w + 1, 1, body);
      if (j % 4 != 3)
        a.box(x, top + j, w + 1, 1, tip);
      if (j % 5 == 4)
        a.box(x - w - 2, top + j, 2 * w + 5, 1, body);
    }
  }
}
void ridge(Art a, int base, int period, int offset, Pixel p, Pixel light) {
  for (int i = 0; i < W; i += 2) {
    int j = (i + offset) % period,
        h = std::abs(period / 2 - j) * 2 / 3 + noise((i + offset) / 6) % 4;
    a.box(i, base - h, 2, h + 1, p);
    if (j < period / 2)
      a.box(i, base - h, 2, h / 4 + 1, light);
  }
}
void water(Art a, int lightX, Pixel glow, Pixel ripple, unsigned t) {
  for (int i = 0; i < 140; i++) {
    auto r = noise(i + 40);
    int y = 157 + r % 83, x = (r >> 11) % W;
    int width = 3 + (r >> 18) % 24;
    if ((i + t / 1100) % 5 != 0)
      a.box(x, y, width, 1, i % 5 ? ripple : glow);
  }
  for (int i = 0; i < 35; i++) {
    int y = 156 + i * 2;
    int w = 2 + int(noise(i + 8) % (7 + i));
    int shift = int(noise(i + 23 + t / 900) % 13) - 6;
    a.box(lightX + shift - w / 2, y, w, i % 6 ? 1 : 2, i % 4 ? glow : moon);
  }
}
void moonLake(Art a, unsigned t) {
  a.box(0, 0, W, H, sky);
  a.box(0, 92, W, 64, violet);
  a.box(0, 121, W, 35, orchid);
  a.box(0, 141, W, 15, mist);
  for (int i = 0; i < 108; i++) {
    auto r = noise(i + 24);
    int x = r % 400, y = (r >> 16) % 117;
    if (x > 65 && x < 334 && y >= 33 && y < 118)
      continue;
    int k = (t / 720 + i) % 13 == 0 ? 2 : 0;
    a.box(x - k, y, 2 * k + 1, 1, moon);
    a.box(x, y - k, 1, 2 * k + 1, k ? moon : mist);
  }
  a.sun(347, 39, 19, moon);
  a.sun(354, 33, 17, sky);
  for (int i = 0; i < 22; i++) {
    int x = noise(i + 71) % 397, y = 112 + noise(3 * i) % 31;
    a.box(x, y, 8 + noise(i) % 44, 1, mist);
  }
  ridge(a, 155, 110, 49, lake, wave);
  ridge(a, 163, 74, 7, spruce, violet);
  a.box(0, 156, W, 84, lake);
  a.box(0, 156, W, 2, orchid);
  water(a, 347, apricot, violet, t);
  // Cabin lights and the narrow headland.
  for (int i = 0; i < 152; ++i) {
    int h = (152 - i) / 9 + noise(i / 5) % 3;
    a.box(i, 174 - h, 1, h, midnight);
    a.box(i, 174, 1, 1, orchid);
  }
  for (int x = 3; x < 138; x += 7)
    fir(a, x, 156 + x / 10, 12 + noise(x) % 24, spruce, violet);
  a.box(65, 142, 39, 23, midnight);
  a.box(68, 143, 33, 20, rgb(0x573351));
  a.box(71, 130, 5, 12, midnight);
  for (int j = 0; j < 13; j++)
    a.box(74 - j, 129 + j, 21 + 2 * j, 1, j < 2 ? mist : midnight);
  a.box(81, 149, 8, 15, midnight);
  for (int x : {70, 92}) {
    a.box(x - 1, 148, 9, 9, midnight);
    a.box(x, 149, 7, 7, amber);
    a.box(x + 3, 149, 1, 7, wine);
    a.box(x, 152, 7, 1, wine);
    for (int j = 0; j < 8; j++)
      a.box(x + int((t / 800 + j) % 5), 177 + 3 * j, 2 + noise(j) % 6, 1, j % 2 ? coral : amber);
  }
  for (int i = 0; i < 4; i++) {
    int z = (t / 520 + i * 6) % 24;
    a.box(72 - z / 4, 128 - z, 3 + z / 4, 2, orchid);
  }
  for (int side : {0, 1}) {
    for (int i = 0; i < 125; i += 2) {
      int h = 41 - i / 3 + noise(i / 5 + side) % 6;
      a.box(side ? 398 - i : i, 240 - h, 2, h, midnight);
    }
    for (int i = 0; i < 6; i++) {
      int x = side ? 396 - i * 12 : 3 + i * 10;
      fir(a, x, 214 + i * 4, 114 - i * 15 + noise(x) % 16, midnight, spruce);
    }
  }
}
void sunrise(Art a, unsigned t) {
  a.box(0, 0, W, H, peach);
  a.box(0, 90, W, 66, apricot);
  a.box(0, 129, W, 27, rgb(0xf68e69));
  ridge(a, 160, 81, 11, coral, apricot);
  a.sun(299, 143, 34, moon);
  for (int i = 0; i < 12; i++) {
    int x = int((noise(i + 80) % 510 + t / 720) % 510) - 79,
        y = i < 7 ? 12 + noise(i) % 18 : 117 + noise(i) % 24;
    Pixel p = i < 7 ? moon : peach;
    a.box(x, y, 35 + noise(i) % 39, 2, p);
    a.box(x + 8, y - 3, 29, 4, p);
    a.box(x + 12, y - 6, 8 + noise(i) % 16, 5, p);
  }

  for (int j = 0; j < 3; j++)
    a.box(266, 139 + 5 * j, 67, 1 + j, apricot);
  a.box(0, 156, W, 84, rgb(0xc36465));
  a.box(0, 156, W, 2, moon);
  water(a, 299, peach, coral, t);
  // Maritime signal tower with a striped masonry shaft.
  for (int j = 0; j < 63; j++) {
    int w = 6 + j / 11;
    a.box(64 - w, 102 + j, 2 * w + 1, 1, slate);
    a.box(65 - w, 102 + j, 2 * w - 1, 1, j / 12 % 2 ? coral : moon);
    a.box(65 - w, 102 + j, 4, 1, j / 12 % 2 ? wine : apricot);
  }
  for (int y : {107, 126, 144})
    a.box(65, y, 3, 5, slate);
  a.box(54, 99, 21, 4, slate);
  a.box(57, 88, 15, 11, slate);
  a.box(60, 90, 9, 8, moon);
  a.box(63, 76, 2, 12, slate);
  for (int j = 0; j < 9; j++)
    a.box(63 - j, 81 + j, 3 + 2 * j, 1, slate);
  for (int j = 0; j < 136; j += 2) {
    int top = 143 + j / 4 + noise(j / 9) % 4;
    a.box(j, top, 2, 192 - top, slate);
    a.box(j, top, 2, 4, wine);
    if (j % 11 < 3)
      a.box(j, top + 6, 2, (191 - top) / 2, wine);
  }
  a.box(0, 192, 148, 1, peach);
  for (int x = 7; x < 119; x += 10) {
    int y = 140 + x / 4;
    a.box(x, y - 2, 2, 9, slate);
    a.box(x, y, 12, 1, slate);
  }
  for (int i = 0; i < 10; i++) {
    int w = 2 + noise(i + 6) % 6;
    int x = 121 + noise(i + 70) % 46;
    a.box(x - w, 192 - w / 2, w * 2 + 1, w / 2 + 1, slate);
    a.box(x - w - 4, 193, w * 2 + 8, 1, peach);
  }
  for (int i = 0; i < 4; i++) {
    int x = 324 + (i * 16 + t / 350) % 66, y = 76 - 9 * (i % 3);
    for (int j = -4; j <= 4; j++)
      a.box(x + j, y - std::abs(j) / 2 - ((t / 550 + i) % 2 && std::abs(j) > 2), 1, 1, wine);
  }
  for (int x = 0; x < 400; x += 2) {
    int h = std::max(0, abs(204 - x) - 69) / 3 + noise(x / 6) % 6;
    a.box(x, H - h, 2, h, slate);
    if (h > 12) {
      int stem = 2 + noise(x + 44) % 9;
      a.box(x, H - h - stem, 1, stem + 3, wine);
      if (noise(x) % 5 == 1) {
        a.box(x - 1, H - h - stem - 5, 3, 7, slate);
        a.box(x + 1, H - h - stem - 4, 1, 3, coral);
      }
    }
  }
}
void digits(Art a, Face face, int seconds, bool hour12) {
  bool known = seconds >= 0;
  int h = known ? seconds / 3600 : 0, m = known ? (seconds / 60) % 60 : 0;
  bool pm = h >= 12;
  if (hour12)
    h = (h + 11) % 12 + 1;
  int d[] = {h / 10, h % 10, m / 10, m % 10};
  bool plain = face == Face::Plain;
  Pixel color = face == Face::Sunrise ? slate : moon;
  int k = plain ? 9 : 6;
  int x = 200 - 18 * k, y = (plain ? 120 : 68) - 11 * k / 2;
  if (hour12 && known && h < 10)
    x -= 4 * k;
  int positions[] = {0, 8, 21, 29};
  for (int i = 0; i < 4; i++) {
    if (hour12 && known && h < 10 && i == 0)
      continue;
    auto &glyph = numerals[known ? d[i] : 10];
    for (int row = 0; row < 11; row++)
      for (int col = 0; col < 7; col++) {
        if (glyph[row] & (64 >> col))
          a.box(x + positions[i] * k + col * k, y + row * k, k, k, color);
      }
  }
  for (int v : {3, 7})
    a.box(x + 17 * k, y + v * k - k / 2, k * 2, k * 2,
          face == Face::Sunrise ? wine
          : plain               ? amber
                                : apricot);
  if (hour12 && known && a.div == 1) {
    int top = y + 11 * k + (plain ? 8 : 5);
    if (!plain)
      a.box(185, top - 2, 30, 18, face == Face::Lake ? violet : apricot);
    a.c.text(189, top, pm ? "PM" : "AM", color, 2);
  }
}
void faceArt(Art a, Face face, int seconds, bool hour12, unsigned tick) {
  if (face == Face::Lake)
    moonLake(a, tick);
  else if (face == Face::Sunrise)
    sunrise(a, tick);
  else
    a.box(0, 0, W, H, rgb(0x080911));
  digits(a, face, seconds, hour12);
}
} // namespace
void App::timeTap(int x, int y) {
  if (y >= 193 && y < 226) {
    if (x >= 45 && x < 187)
      setClockVisible(false);
    else if (x >= 213 && x < 355) {
      syncClock(editMinutes * 60, now);
      manualTime = true;
    }
    return;
  }
  if (!((y >= 44 && y < 77) || (y >= 145 && y < 178)))
    return;
  int sign = y < 77 ? 1 : -1;
  int hour = editMinutes / 60, minute = editMinutes % 60;
  if (x >= 72 && x < 168)
    hour = (hour + 24 + sign) % 24;
  if (x >= 232 && x < 328)
    minute = (minute + 60 + sign) % 60;
  editMinutes = hour * 60 + minute;
}
void App::drawClock(Canvas &c) const {
  if (editMinutes >= 0) {
    c.box(0, 0, W, H, ink);
    c.text(116, 13, "Set local time", paper, 2);
    c.text(110, 32, "24-hour time  /  Syncs via USB", faded);
    for (int i = 0; i < 2; i++) {
      int x = 72 + i * 160;
      for (int y : {44, 145}) {
        c.box(x, y, 96, 33, rgb(0x332946));
        c.box(x + 41, y + 15, 14, 3, mint);
        if (y == 44)
          c.box(x + 47, y + 9, 3, 15, mint);
      }
      int value = i ? editMinutes % 60 : editMinutes / 60;
      for (int j = 0; j < 2; j++) {
        auto &glyph = numerals[j ? value % 10 : value / 10];
        for (int row = 0; row < 11; row++)
          for (int col = 0; col < 7; col++)
            if (glyph[row] & (64 >> col))
              c.box(x + 10 + j * 40 + col * 5, 83 + row * 5, 5, 5, paper);
      }
    }
    c.box(196, 97, 7, 7, amber);
    c.box(196, 119, 7, 7, amber);
    c.frame(45, 193, 142, 33, faded);
    c.text(93, 202, "Back", paper, 2);
    c.box(213, 193, 142, 33, amber);
    c.text(237, 202, "Set time", ink, 2);
    return;
  }
  faceArt({c, 0, 0, 1}, settings.face, clockSeconds(), settings.hour12, anim());
}
void App::drawSaver(Canvas &c) const {
  for (int i = 0; i < int(Face::Count); ++i) {
    int x = 8 + 130 * i;
    bool current = int(settings.face) == i;
    c.box(x, 26, 124, 84, current ? rgb(0x432c37) : rgb(0x272139));
    faceArt({c, x + 12, 30, 4}, Face(i), clockSeconds(), settings.hour12, 0);
    c.frame(x, 26, 124, 84, current ? amber : edge);
    if (current)
      c.frame(x + 1, 27, 122, 82, amber);
    c.text(x + 62 - 3 * int(strlen(faceNames[i])), 96, faceNames[i], current ? amber : paper);
  }
  const char *labels[] = {"When idle", "Delay", "Time format"};
  char buf[16];
  snprintf(buf, sizeof buf, "%d min", Settings::minutes[settings.timeout]);
  const char *values[] = {!settings.timeout    ? "Stay on"
                          : settings.clockIdle ? "Show clock"
                                               : "Sleep when empty",
                          settings.timeout ? buf : "Off", settings.hour12 ? "12 hour" : "24 hour"};
  for (int i = 0; i < 3; i++) {
    int y = 119 + i * 23;
    c.text(16, y, labels[i]);
    c.text(205, y, values[i], mint);
    c.text(375, y, ">", amber);
    c.box(13, y + 14, 374, 1, edge);
  }
  if (manualTime) {
    c.frame(10, 185, 120, 24, mint);
    c.text(46, 193, "Set time", mint);
  }
  int start = manualTime ? 140 : 10;
  c.box(start, 185, 390 - start, 24, amber);
  c.text((390 + start) / 2 - 42, 193, localSeconds < 0 ? "Set local time" : "Show clock now", ink);
}
void App::saverTap(int x, int y) {
  if (y < 111) {
    if (x < 8 || y < 26)
      return;
    int i = (x - 8) / 130;
    if (i >= int(Face::Count) || (x - 8) % 130 >= 124)
      return;
    settings.face = Face(i);
  } else if (y < 134) {
    if (!settings.timeout) {
      settings.timeout = 1;
      settings.clockIdle = 0;
    } else if (!settings.clockIdle)
      settings.clockIdle = 1;
    else {
      settings.clockIdle = 0;
      settings.timeout = 0;
    }
  } else if (y < 157) {
    if (!settings.timeout)
      return;
    constexpr uint8_t next[] = {0, 2, 3, 5, 1, 4};
    settings.timeout = next[settings.timeout];
  } else if (y < 180)
    settings.hour12 ^= 1;
  else if (y >= 185 && y < 209 && x >= 10 && x < 390) {
    if (manualTime && x >= 130 && x < 140)
      return;
    setClockVisible(true);
    if (manualTime && x < 130)
      editMinutes = clockSeconds() / 60;
    return;
  } else
    return;
  changed = true;
}
} // namespace pid
