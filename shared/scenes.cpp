#include "scenes.hpp"
#include "../assets/pods.hpp"
namespace pid {
namespace {
constexpr Pixel midnight = rgb(0x14152e), deep = rgb(0x302856), violet = rgb(0x644a96),
                iris = rgb(0x9e79cc), rose = rgb(0xff8894), peach = rgb(0xffbd8c),
                sun = rgb(0xffebad), snow = rgb(0xe1f6ff), stone = rgb(0x53405b),
                sky = rgb(0x638bc4), spruce = rgb(0x22414b), teal = rgb(0x276560),
                grass = rgb(0x56ae6e), moss = rgb(0xabda76);
unsigned mix(unsigned v) {
  v = v * 2654435761u;
  v ^= v >> 13;
  v *= 0x85ebca6b;
  return v ^ (v >> 16);
}
void star(Canvas &c, int x, int y, int n, Pixel col) {
  c.box(x - n, y, n * 2 + 1, 1, col);
  c.box(x, y - n, 1, 2 * n + 1, col);
  c.dot(x, y, paper);
}
void disc(Canvas &c, int x, int y, int r, Pixel col) {
  int w = r;
  for (int i = 0; i <= r; ++i) {
    while (w * w + i * i > r * r)
      --w;
    c.box(x - w, y + i, 2 * w + 1, 1, col);
    if (i)
      c.box(x - w, y - i, 2 * w + 1, 1, col);
  }
}
void pine(Canvas &c, int x, int y, int h, Pixel trunk, Pixel needles, Pixel tip) {
  c.box(x - 1, y - h, 3, h, trunk);
  for (int k = 0; k < 3; k++) {
    int n = h * (k + 4) / 15;
    for (int i = 0; i <= n; i++) {
      int w = (i * 2 + 1) / 3, top = y - h + k * h / 4 + i;
      c.box(x - w, top, w * 2 + 1, 1, i <= n / 3 ? tip : needles);
      if (i <= n / 2)
        c.box(x - w, top, w, 1, tip);
      if (i > n / 2)
        c.dot(x + w, top, trunk);
    }
  }
}
void snowyWindow(Canvas &c, int x, int y, int w, int h, unsigned tick) {
  c.box(x, y, w, h, deep);
  c.box(x, y + h / 3, w, h * 2 / 3, violet);
  c.box(x, y + h / 2, w, h / 2, iris);
  disc(c, x + w / 3, y + 12, 7, snow);
  for (int i = 0; i < w; i++) {
    int peak = abs(i % 56 - 28) * 2 / 3;
    int ridge = y + 13 + peak;
    c.box(x + i, ridge, 1, h - 13 - peak, sky);
    if (peak < 5 + int(mix(i / 3) % 4))
      c.box(x + i, ridge, 1, 3, snow);
  }
  c.box(x, y + h - 7, w, 7, snow);
  for (int i = 6; i < w - 6; i += 9)
    pine(c, x + i, y + h - 3, 13 + mix(i) % 13, deep, spruce, rgb(0x9dd8ee));
  for (int i = 0; i < w / 2; i++) {
    auto r = mix(i + 17);
    int sx = x + (r % w + tick / 320) % w, sy = y + ((r >> 12) % h + tick / 130) % h;
    c.dot(sx, sy, snow);
    if (i % 5 == 0)
      c.dot(sx, sy + 1, snow);
  }
  for (int i = x + 35; i < x + w; i += 36) {
    c.box(i - 2, y, 4, h, midnight);
    c.box(i - 1, y, 1, h, stone);
  }
  c.box(x, y + 9, w, 2, stone);
  c.frame(x - 2, y - 2, w + 4, h + 4, ink);
  c.box(x - 3, y + h, w + 6, 2, peach);
}
void fire(Canvas &c, int x, int y, unsigned tick, bool on) {
  c.box(x - 26, y - 48, 53, 48, stone);
  for (int i = 0; i < 8; i++)
    for (int j = 0; j < 3; j++) {
      int dx = x - 25 + j * 17;
      c.box(dx, y - 47 + 6 * i, 16, 5, (i + j) % 3 ? rgb(0x806373) : rgb(0x655067));
      c.box(dx + 2, y - 46 + 6 * i, 6, 1, rgb(0x947076));
    }
  c.box(x - 30, y - 32, 61, 5, rgb(0x713840));
  c.box(x - 30, y - 33, 61, 2, peach);
  c.box(x - 17, y - 25, 35, 25, ink);
  c.box(x - 14, y - 27, 29, 27, ink);
  c.box(x - 16, y - 22, 33, 22, rgb(0x4e2338));
  if (on) {
    for (int i = -12; i <= 12; i += 4) {
      int h = 10 + (12 - abs(i)) / 2 + int(mix(i + tick / 180) % 8) - 4;
      for (int j = 0; j < h; j++) {
        int w = j < h / 3 ? 4 : j < 2 * h / 3 ? 3 : 1;
        c.box(x + i - w + (j / 4) % 2, y - j - 3, w * 2, 1,
              j < 6    ? sun
              : j < 12 ? amber
                       : rgb(0xf26841));
      }
    }
    for (int i = 0; i < 6; i++) {
      c.dot(x - 10 + mix(i + 5) % 21, y - 8 - (tick / 120 + i * 7) % 17, sun);
    }
  }
  c.box(x - 15, y - 3, 30, 3, ink);
  c.box(x - 13, y - 4, 26, 2, rgb(0x9d4840));
  for (int dx : {-20, 18}) {
    c.box(x + dx, y - 41, 3, 8, paper);
    if (on)
      c.box(x + dx + 1, y - 44, 1, 3, amber);
  }
  c.frame(x - 6, y - 46, 13, 12, amber);
  c.text(x - 2, y - 44, "*", sun);
}
} // namespace
void lodge(Canvas &c, unsigned tick, bool online, bool open) {
  c.box(0, 0, W, H, rgb(0x382437));
  for (int j = 0; j < 6; j++) {
    c.box(0, 21 + j * 9, W, 8, rgb(0x7a4042));
    c.box(0, 22 + j * 9, W, 1, rgb(0xa85840));
  }
  for (int j = 0; j < W; j += 17) {
    c.box(j, 76, 16, 140, (j % 3) ? rgb(0x482b37) : rgb(0x51303b));
    c.box(j + 1, 76, 1, 140, rgb(0x693943));
    for (int i = 78 + mix(j) % 37; i < 215; i += 38)
      c.box(j, i, 16, 1, ink);
  }
  for (int x : {68, 200, 331}) {
    c.box(x - 58, 84, 117, 121, rgb(0x23343e));
    c.frame(x - 56, 86, 113, 117, rgb(0xad5a4b));
    c.frame(x - 54, 88, 109, 113, rgb(0x49817b));
    for (int i = -49; i < 51; i += 8)
      for (int y : {91, 145, 198}) {
        c.box(x + i - 2, y, 5, 1, rgb(0xad6350));
        c.box(x + i, y - 2, 1, 5, rgb(0xad6350));
        c.dot(x + i, y, peach);
      }
  }
  snowyWindow(c, 55, 24, 109, 44, tick);
  snowyWindow(c, 215, 24, 109, 44, tick);
  fire(c, 189, 75, tick, online);
  c.box(8, 25, 37, 52, ink);
  c.box(11, 28, 31, 49, open ? deep : rgb(0x834637));
  if (!open) {
    for (int i = 0; i < 5; i++)
      c.box(13 + 6 * i, 28, 1, 47, rgb(0x603039));
    c.frame(15, 33, 23, 18, ink);
    c.box(16, 34, 21, 16, sky);
    c.box(26, 34, 2, 16, ink);
    c.box(16, 41, 21, 2, ink);
    c.box(34, 58, 4, 2, amber);
  }
  pine(c, 365, 79, 54, ink, spruce, grass);
  for (int i = 0; i < 22; i++) {
    int y = 38 + mix(i) % 33;
    int range = (y - 25) / 4;
    c.box(365 + int(mix(i + 9) % (2 * range + 1)) - range, y, 2, 2,
          (i + tick / 750) % 3 ? amber : rose);
  }
  star(c, 365, 26, 4, sun);
  for (int dx : {44, 331})
    for (int i = 0; i < 5; ++i) {
      int y = 70 - (i / 2) * 4, x = dx + (i % 2) * 8;
      c.box(x - 4, y - 3, 9, 7, ink);
      c.box(x - 3, y - 2, 7, 5, rgb(0xab6148));
      c.box(x - 1, y - 1, 3, 3, peach);
    }
}
namespace {
constexpr Pixel lavender = rgb(0xa29acc), cloudEdge = rgb(0xfcc5ae), cloudTop = rgb(0xffe7c6),
                cliff = rgb(0x664564), clay = rgb(0xa9645a), bark = rgb(0x804954),
                leafShadow = rgb(0x30565a);
void cloud(Canvas &c, int x, int y, int k) {
  for (int i = 0; i < 4; i++) {
    int r = (i == 1 ? 8 : i == 2 ? 6 : 4) * k;
    disc(c, x + (i - 2) * 7 * k, y - r / 2, r, cloudEdge);
    disc(c, x + (i - 2) * 7 * k, y - r / 2 - 2 * k, r, cloudTop);
  }
  c.box(x - 19 * k, y - 1, 35 * k, 3 * k, cloudEdge);
  c.box(x - 25 * k, y + 4 * k, 13 * k, 1, cloudTop);
}
void blossom(Canvas &c, int x, int y, Pixel color) {
  c.box(x, y - 5, 1, 6, teal);
  c.box(x - 2, y - 2, 2, 1, grass);
  c.box(x - 2, y - 6, 5, 3, color);
  c.box(x - 1, y - 7, 3, 5, color);
  c.dot(x, y - 5, amber);
}
void grove(Canvas &c, int x, int y, int r) {
  c.box(x - 2, y - r - 5, 5, r + 6, bark);
  for (int i = 0; i < 5; i++) {
    int dx = x + (i - 2) * (r / 2), dy = y - r * 2 + abs(i - 2) * 3;
    disc(c, dx, dy, r * 2 / 3, leafShadow);
    disc(c, dx, dy - 2, r * 2 / 3, grass);
    disc(c, dx - 1, dy - 5, r / 2, moss);
    c.box(dx, dy - 2, 2, 2, rose);
  }
}
void archipelago(Canvas &c, unsigned tick, bool online) {
  c.box(0, 0, W, H, rgb(0x739bd3));
  c.box(0, 54, W, 70, rgb(0x96c4e3));
  c.box(0, 112, W, 104, rgb(0xffc1af));
  if (online) {
    disc(c, 257, 49, 17, sun);
    for (int i = 0; i < 6; i++)
      cloud(c, int((i * 91 + tick / 260) % 550) - 70, 42 + int(mix(i) % 17), 1 + i % 2);
  } else {
    c.box(0, 21, W, 43, deep);
    c.box(0, 64, W, 48, violet);
    disc(c, 257, 44, 14, snow);
    disc(c, 262, 41, 12, deep);
    for (int i = 0; i < 60; i++) {
      int x = mix(i) % W;
      if (abs(x - 257) > 17)
        star(c, x, 26 + mix(i + 73) % 36, (i + tick / 600) % 8 == 0, snow);
    }
  }
  for (int x = 0; x < W; x++) {
    int h = 15 + abs(x % 78 - 39) + int(mix(x / 4) % 5);
    c.box(x, 145 - h, 1, h, lavender);
    if (h > 51)
      c.box(x, 145 - h, 1, 5, cloudEdge);
  }
  for (int i = 0; i < 8; i++)
    cloud(c, ((i * 73 + tick / 400) % 560) - 72, 124 + int(mix(i + 3) % 17), 2);
  for (int x = 0; x < W; x++) {
    int h = abs((x + 9) % 100 - 50) + int(mix(x / 3) % 6);
    c.box(x, 192 - h, 1, h + 24, rgb(0xbd84a8));
    if (h > 46)
      c.box(x, 192 - h, 1, 3, cloudTop);
  }
  for (int i = 0; i < 7; i++)
    cloud(c, i * 72, 209 + int(mix(i + 10) % 12), 2);
  for (int i = 0; i < 24; i++) {
    int x = mix(i * 53) % 397, y = 27 + mix(i + 24) % 174;
    if ((tick / 520 + unsigned(i)) % 5 == 1)
      star(c, x, y, 1, paper);
  }
}
void island(Canvas &c, int x, int y, int k, unsigned tick) {
  for (int dy = 0; dy < 27; dy++) {
    int w = 53 - dy / 2 - (dy > 15 ? (dy - 15) * 3 : 0);
    c.box(x - w, y + dy, 2 * w + 1, 1, dy < 20 ? bark : cliff);
  }
  for (int u = -49; u <= 47; u += 6) {
    int depth = 9 + int(mix(k * 143 + u) % 10);
    c.box(x + u, y + 2, 5, depth, mix(k - u) % 3 ? clay : cliff);
    if (mix(k - u) % 5 == 0) {
      for (int i = 0; i < depth + 5; i += 2)
        c.box(x + u + ((i / 2) % 2), y + i, 2, 3, i % 4 ? teal : grass);
    }
  }
  if (k == 0 || k == 2 || k == 4) {
    int wx = x + (k ? 22 : -28);
    c.box(wx - 1, y + 10, 13, 38, sky);
    c.box(wx + 1, y + 11, 9, 36, snow);
    c.box(wx + 3, y + 11, 5, 39, rgb(0x70d5e0));
    for (int i = 0; i < 6; i++)
      c.box(wx + 1 + (i * 6) % 10, y + 12 + (tick / 68 + i * 7) % 32, 1, 4, snow);
    disc(c, wx + 3, y + 48, 4, cloudTop);
    disc(c, wx + 9, y + 50, 5, cloudTop);
  }
  c.box(x - 54, y - 2, 109, 8, leafShadow);
  c.box(x - 52, y - 4, 105, 8, grass);
  c.box(x - 50, y - 6, 101, 7, moss);
  c.box(x - 46, y - 7, 93, 2, sun);
  for (int i = -50; i < 53; i += 4) {
    int h = mix(i + k * 25) % 5;
    c.box(x + i, y + 1, 4, h, grass);
    c.box(x + i, y + 4, 2, h, teal);
    if (h % 2 == 0)
      c.box(x + i, y - 1, 3, 1, grass);
  }
  if (k % 2 == 0)
    grove(c, x + 41, y - 5, 9);
  else
    grove(c, x - 45, y - 4, 7);
  for (int i : {-49, -36, 35, 47})
    blossom(c, x + i, y - 2, i % 2 == 0 ? rose : snow);
}
void miniTerminal(Canvas &c, int x, int y, State s, unsigned tick) {
  c.box(x - 12, y - 16, 25, 18, ink);
  c.box(x - 11, y - 15, 23, 16, paper);
  c.box(x - 9, y - 13, 19, 11, spruce);
  c.box(x - 13, y + 1, 27, 3, stone);
  c.box(x - 11, y + 1, 24, 1, snow);
  for (int i = 0; i < 3; i++) {
    int n = tick / (s == State::Testing ? 150 : 420);
    c.box(x - 7, y - 11 + i * 3, 3 + mix(i + (s == State::Testing ? n : 0)) % 10, 1,
          i == 1 ? paper : colors[int(s)]);
  }
  if ((s == State::Working || s == State::Testing) && (tick / 360) % 2 == 0)
    c.box(x + 6, y - 6, 1, 2, mint);
}
// A staggered hop for each island. A completed mascot smiles and takes off,
// leaving the project plate behind. Independent of the shared office aisle.
struct Hop {
  bool visible;
  int height;
};
Hop hop(const App &a, int n) {
  auto &m = a.moves[n];
  if (a.world.agents[n].state == State::Done) {
    if (!a.settings.motion || !m.leaving || a.now >= m.transition + 1800)
      return {false, 0};
    int elapsed = int(a.now - m.transition);
    return {true, std::max(0, elapsed - 900) / 60};
  }
  if (!a.settings.motion || !m.entering)
    return {true, 0};
  auto start = m.transition + 110 * (n % Seats);
  if (a.now < start)
    return {false, 0};
  int elapsed = int(a.now - start);
  if (elapsed >= 700)
    return {true, 0};
  constexpr int jump[] = {11, 9, 7, 4, 1, 0, 2, 3, 2, 1};
  return {true, jump[elapsed / 70]};
}
void pose(Canvas &c, int x, int y, int look, State s, unsigned tick, int scale = 1) {
  mascot(c, x, y, look, s, tick, scale);
  if (s == State::Waiting || s == State::Error || s == State::Done)
    badge(c, x + 18 * scale, y - (scale == 1 ? 35 : 27) * scale, s, tick);
  else if (s == State::Thinking)
    for (int i = 0; i <= int(tick / 380 % 4); i++)
      c.box(x + scale * (14 + i * 3), y - 23 * scale, scale * 2, scale * 2, paper);
  else if (s == State::Idle)
    c.text(x + 16 * scale, y - 22 * scale - int(tick / 410 % 4), "z", paper, scale);
  else if (s == State::Reading) {
    c.box(x - scale * 8, y - 5 * scale, scale * 16, 7 * scale, ink);
    for (int i : {-1, 1}) {
      c.box(x + i * 4 * scale - 3 * scale, y - 6 * scale, 6 * scale, 7 * scale, paper);
      for (int j = 0; j < 2; j++)
        c.box(x + i * 4 * scale - 2 * scale, y + scale * (-4 + 2 * j), 4 * scale, scale, clay);
    }
  } else if (s == State::Working) {
    c.box(x - scale * 9, y, scale * 18, scale * 3, ink);
    for (int i = 0; i < 8; i++)
      c.box(x + scale * (-8 + i * 2), y + scale, scale, scale,
            i == int(tick / 120 % 8) ? amber : snow);
  } else if (s == State::Testing) {
    for (int i = 0; i < 3; i++)
      c.box(x + (17 + i * 3) * scale, y - 22 * scale, 2 * scale, 2 * scale,
            (tick / 220) % 3 == unsigned(i) ? mint : teal);
  }
}
} // namespace
void garden(Canvas &c, const App &a) {
  unsigned tick = a.anim();
  archipelago(c, tick, a.online);
  for (int i = 0; i < Seats; i++) {
    int x = 69 + (i % 3) * 131, y = 95 + (i / 3) * 83;
    island(c, x, y, i, tick);
    int n = a.page * Seats + i;
    if (n >= a.world.count)
      continue;
    auto v = a.world.agents[n];
    v.seconds = a.runtime(v);
    auto &m = a.moves[n];
    int look = (m.look + a.settings.cast) % 6;
    const auto [visible, rise] = hop(a, n);
    if (visible) {
      c.box(x - 25, y - 4, 28, 2, teal);
      if (rise)
        for (int j = -2; j <= 2; j++)
          star(c, x - 12 + j * 8, y - 8 - (tick / 90 + unsigned(j) * 5) % 22, 2, sun);
      pose(c, x - 11, y - 9 - rise, look, v.state, tick);
      miniTerminal(c, x + 19, y - 7, v.state, tick);
    }
    c.box(x - 50, y + 6, 101, 15, cliff);
    nameplate(c, x, y + 8, v, a.settings.privacy);
  }
  if (!a.online) {
    for (int y = 64; y < 214; y++)
      for (auto &p : c.pixels[y])
        p = Pixel(((p & 0xf7de) >> 1) + rgb(0x080818));
    for (int i = 0; i < 26; i++) {
      int x = mix(2 * i) % W;
      int y = 70 + mix(i + 4) % 132 + art::hover[(tick / 550 + i) % 8];
      star(c, x, y, (tick / 440 + i) % 4 == 0, sun);
    }
  }
}
namespace {
void stars(Canvas &c, int x, int y, int w, int h, unsigned tick) {
  c.box(x, y, w, h, midnight);
  for (int i = 0; i < w * h / 300; i++) {
    unsigned r = mix(i + 32);
    int sx = x + 2 + r % (w - 4), sy = y + 2 + (r >> 16) % (h - 4);
    if (i % 13 == 0)
      star(c, sx, sy, (tick / 480 + i) % 3, snow);
    else
      c.dot(sx, sy, i % 4 ? iris : snow);
  }
}
void saturn(Canvas &c, int x, int y, int r) {
  disc(c, x, y, r, violet);
  for (int i = -r + 1; i < r; ++i) {
    int w = 0;
    while ((w + 1) * (w + 1) + i * i < r * r)
      ++w;
    Pixel p = i < -r / 2 ? sun : i < r / 6 ? peach : i < r * 2 / 3 ? rose : iris;
    c.box(x - w, y + i, 2 * w + 1 - std::min(2 * w, abs(i + r / 2) / 4), 1, p);
    if ((i + 3 * r) % 7 == 0)
      c.box(x - w, y + i, w, 1, i < 0 ? rose : iris);
  }
  for (int j = -2 * r; j <= 2 * r; j++) {
    int h = (4 * r * r - j * j) / (r * 12);
    int top = y - j / 4;
    if (abs(j) >= r)
      c.box(x + j, top - h, 1, 2, iris);
    c.box(x + j, top + h - 1, 1, 3, rose);
    c.box(x + j, top + h - 1, 1, 1, sun);
  }
}
void pad(Canvas &c, int x, int y, unsigned tick, Pixel glow) {
  for (int i = -7; i <= 7; i++) {
    int w = 71 - i * i / 2;
    c.box(x - w, y + 7 + i, w * 2, 1, deep);
    c.box(x - w, y + 3 + i, w * 2, 1, violet);
    c.box(x - w, y + i, w * 2, 1, iris);
    c.box(x - w + 6, y + i, 2 * w - 12, 1, abs(i) >= 6 ? glow : deep);
  }
  for (int j = -6; j <= 6; j++)
    c.box(x + j * 8 - 2, y + 10, 5, 2, (j + 7 + tick / 160) % 5 == 0 ? snow : glow);
}
} // namespace
void orbit(Canvas &c, const App &a) {
  unsigned tick = a.anim();
  stars(c, 0, 21, W, 193, tick);
  c.box(185, 29, 215, 112, midnight);
  saturn(c, 42, 54, 19);
  for (int i = 0; i < 3; i++) {
    int x = 161 + 4 * i - int(tick / 360 % 22), y = 32 + i * 4 + int(tick / 360 % 22) / 3;
    for (int j = 0; j < 5; j++)
      c.box(x - 3 * j, y + j, 4, 1, j == 4 ? snow : violet);
  }
  int n = a.focus();
  if (n >= a.world.count) {
    pad(c, 101, 130, tick, iris);
    c.text(193, 74, "Orbit", lilac, 2);
    c.text(193, 100, a.online ? "Waiting for agents" : "After hours", snow);
    return;
  }
  const auto &v = a.world.agents[n];
  const auto &m = a.moves[n];
  Pixel status = colors[int(v.state)];
  int look = (m.look + a.settings.cast) % 6;
  pad(c, 101, 130, tick, art::pods[look].led);
  auto [visible, rise] = hop(a, n);
  if (visible) {
    pose(c, 101, 123 - std::min(rise, 6), look, v.state, tick, 3);
  } else
    star(c, 101, 92, 5, sun);
  c.box(188, 35, 2, 99, deep);
  c.box(188, 35, 2, 16, status);
  c.text(201, 36, v.name, paper, 2, 16);
  c.text(201, 58, v.provider, lilac);
  c.text(201, 73, a.settings.privacy ? "Private" : v.project, snow, 1, 32);
  char buf[24];
  snprintf(buf, sizeof buf, "%s%s", v.inferred ? "~" : "", states[int(v.state)]);
  c.text(201, 92, buf, status, 2);
  duration(buf, sizeof buf, a.runtime(v));
  c.text(393 - 12 * int(strlen(buf)), 92, buf, paper, 2);
  c.text(201, 118, v.state == State::Waiting ? "Needs attention on PC" : v.operation, status);
  c.box(0, 151, W, 63, rgb(0x201d3e));
  c.box(0, 151, W, 1, violet);
  for (int i = 0; i < Seats; ++i) {
    int idx = a.page * Seats + i, x = (2 * i + 1) * W / (Seats * 2);
    if (idx >= a.world.count) {
      c.box(x - 4, 183, 8, 2, violet);
      continue;
    }
    const auto &agent = a.world.agents[idx];
    Pixel col = colors[int(agent.state)];
    if (n == idx) {
      c.box(x - 32, 152, 64, 62, deep);
      c.box(x - 32, 151, 64, 2, amber);
      for (int j = 0; j < 4; j++)
        c.box(x - 3 + j, 153 + j, 7 - 2 * j, 1, amber);
    }
    if (hop(a, idx).visible)
      mascot(c, x, 192, (a.moves[idx].look + a.settings.cast) % 6, agent.state, tick);
    else
      star(c, x, 179, 4, sun);
    badge(c, x + 22, 158, agent.state, tick);
    if (agent.inferred)
      c.text(x - 27, 159, "~", col);
    const char *title = a.settings.privacy ? "Private" : agent.project;
    c.text(x - 3 * std::min(9, int(strlen(title))), 201, title, col, 1, 9);
  }
}
void postcards(Canvas &c, const App &a) {
  c.box(0, 0, W, H, ink);
  unsigned tick = a.anim();
  for (int i = 0; i < sceneCount; ++i) {
    int x = 10 + 196 * (i % 2), y = 29 + 92 * (i / 2);
    bool current = i == sceneIndex(a.settings.scene);
    Pixel accent = current ? amber : violet;
    c.box(x, y, 184, 85, current ? rgb(0x432c37) : rgb(0x272139));
    if (i == 0) {
      stars(c, x + 2, y + 2, 180, 62, tick);
      disc(c, x + 38, y + 21, 11, paper);
      disc(c, x + 42, y + 18, 10, midnight);
      for (int j = 0; j < 15; ++j) {
        int xx = x + 2 + 12 * j, h = 10 + mix(j) % 24;
        c.box(xx, y + 59 - h, 12, h, j % 2 ? deep : violet);
        for (int k = 0; k < h / 5 - 1; k++)
          for (int dx : {2, 7})
            c.box(xx + dx, y + 61 - h + 5 * k, 3, 2, mix(j * 21 + k + dx) % 4 ? iris : sun);
      }
      for (int dx : {9, 54, 129, 172})
        c.box(x + dx, y + 2, 3, 58, ink);
      humanPortrait(c, x + 81, y + 59, 1, tick);
      c.box(x + 2, y + 54, 180, 10, rgb(0x894550));
      c.box(x + 2, y + 54, 180, 2, peach);
      miniTerminal(c, x + 104, y + 55, State::Working, tick);
      c.box(x + 60, y + 50, 8, 7, sun);
      c.frame(x + 57, y + 51, 5, 5, sun);
      c.box(x + 139, y + 34, 2, 22, amber);
      c.box(x + 133, y + 56, 13, 2, amber);
      for (int k = 0; k < 10; k++)
        c.box(x + 134 - k / 2, y + 29 + k, 11 + k, 1, k > 7 ? sun : amber);
    } else if (i == 1) {
      c.box(x + 2, y + 2, 180, 62, rgb(0x734040));
      for (int j = 0; j < 7; j++)
        c.box(x + 2, y + 6 + 8 * j, 180, 1, bark);
      snowyWindow(c, x + 13, y + 9, 97, 42, tick);
      fire(c, x + 145, y + 62, tick, true);
      pine(c, x + 24, y + 62, 45, ink, spruce, grass);
      star(c, x + 24, y + 16, 3, sun);
      humanPortrait(c, x + 68, y + 60, 4, tick);
      c.box(x + 40, y + 55, 66, 9, clay);
      c.box(x + 40, y + 55, 66, 2, peach);
      miniTerminal(c, x + 88, y + 56, State::Testing, tick);
    } else if (i == 2) {
      c.box(x + 2, y + 2, 180, 62, rgb(0x96c4e3));
      disc(c, x + 140, y + 19, 13, sun);
      cloud(c, x + 32, y + 31, 1);
      cloud(c, x + 150, y + 41, 1);
      c.box(x + 2, y + 52, 180, 12, grass);
      c.box(x + 2, y + 50, 180, 6, moss);
      grove(c, x + 27, y + 54, 11);
      grove(c, x + 154, y + 54, 9);
      for (int j : {41, 51, 96, 126, 162})
        blossom(c, x + j, y + 57, rose);
      mascot(c, x + 69, y + 49, 0, State::Working, tick);
      mascot(c, x + 111, y + 41, 1, State::Thinking, tick);
    } else {
      stars(c, x + 2, y + 2, 180, 62, tick);
      saturn(c, x + 46, y + 30, 19);
      mascot(c, x + 115, y + 57, 2, State::Thinking, tick, 2);
      star(c, x + 163, y + 21, 3, snow);
    }
    c.frame(x, y, 184, 85, accent);
    if (current)
      c.frame(x + 1, y + 1, 182, 83, accent);
    c.text(x + 10, y + 71, sceneNames[i], current ? amber : paper);
    if (current)
      c.text(x + 132, y + 71, "Current", amber);
  }
}
} // namespace pid
