#include "../assets/cast.hpp"
#include "scenes.hpp"
namespace pid {
namespace {
using namespace art;
constexpr Pixel wood = rgb(0x814337), oak = rgb(0xb66342), light = rgb(0xed9954),
                wine = rgb(0x432534), shadow = rgb(0x281928), slate = rgb(0x393044),
                gold = rgb(0xffcc67), white = rgb(0xfff5bf), pine = rgb(0x225350),
                green = rgb(0x4b9971), lime = rgb(0x9ccd77);
constexpr Pixel books[] = {rgb(0xa54a47), rgb(0x538580), rgb(0xc0804d),
                           rgb(0x62557e), rgb(0xb65a51), rgb(0x39808a)};
uint32_t hash(int n) {
  uint32_t x = n * 0x9e3779b1u;
  x ^= x >> 15;
  x *= 0x85ebca6b;
  return x ^ (x >> 13);
}
void pot(Canvas &c, int x, int y, int k = 0) {
  Pixel p[] = {pine, green, lime};
  c.sprite(x - 7, y - 18, leaf, p, k % 2);
  c.box(x - 6, y - 6, 12, 7, ink);
  c.box(x - 5, y - 5, 10, 5, k ? slate : wood);
  c.box(x - 5, y - 5, 3, 4, k ? faded : oak);
  c.box(x - 7, y - 7, 14, 2, k ? paper : light);
  c.box(x - 6, y, 12, 1, shadow);
}
void shelf(Canvas &c, int x, int w, int seed) {
  c.box(x, 25, w, 46, shadow);
  c.frame(x, 25, w, 46, wood);
  c.frame(x + 1, 26, w - 2, 44, oak);
  for (int j = 0; j < 3; j++) {
    int y = 39 + 14 * j;
    c.box(x - 1, y, w + 2, 3, wood);
    c.box(x - 1, y, w + 2, 1, light);
    for (int u = x + 3; u < x + w - 5;) {
      auto r = hash(u + seed * j);
      int h = 6 + r % 6, b = 2 + (r >> 4) % 3;
      if ((r & 63) < 8) {
        u += 5;
        continue;
      }
      c.box(u, y - h, b, h, books[(r >> 7) % 6]);
      c.box(u, y - h + 1, b, 1, r & 128 ? light : wood);
      if (r & 16)
        c.dot(u + 1, y - 2, paper);
      u += b + 1;
    }
  }
}
void city(Canvas &c, unsigned tick) {
  const Pixel sky = rgb(0x22244b), night = rgb(0x363065);
  c.box(101, 21, 198, 51, ink);
  c.box(105, 23, 190, 43, sky);
  c.box(105, 38, 190, 28, night);
  c.box(105, 46, 190, 20, rgb(0x654674));
  for (int i = 0; i < 45; i++) {
    uint32_t s = hash(i);
    c.dot(106 + s % 187, 24 + (s >> 9) % 18, (s + tick / 620) % 5 ? rgb(0x7374af) : white);
  }
  for (int i = -7; i <= 7; i++) {
    int b = abs(i), r = b == 7 ? 2 : b == 6 ? 4 : b >= 4 ? 6 : 7;
    c.box(206 - r, 33 + i, 2 * r + 1, 1, white);
  }
  c.box(207, 30, 4, 2, gold);
  c.box(202, 36, 3, 2, gold);
  for (int layer = 0; layer < 2; layer++)
    for (int x = 105; x < 295;) {
      auto r = hash(x + layer * 33);
      int w = std::min(295 - x, int(7 + r % 11)),
          h = layer ? 7 + (r >> 10) % 15 : 11 + (r >> 9) % 20;
      if (x > 196 && x < 224)
        h = std::min(h, 19);
      int y = 66 - h;
      Pixel block = layer ? rgb(0x16182f) : rgb(0x2f2952);
      if (w > 7) {
        c.box(x + 2, y - 2, w - 5, 3, block);
        if ((r & 32) && !layer) {
          c.box(x + 4, y - 8, 1, 8, block);
          c.dot(x + 4, y - 8, (tick / 800) % 2 ? red : light);
        }
      }
      c.box(x, y, w, h, block);
      for (int a = x + 2; a < x + w - 2; a += 4)
        for (int b = y + 2; b < 64; b += 4) {
          auto v = hash(a * 331 + b);
          if ((v & 7) > 2)
            c.box(a, b, 2, 2,
                  v % 7 == 0   ? gold
                  : v % 4 == 0 ? rgb(0xe78976)
                  : layer      ? rgb(0x446987)
                               : rgb(0x75609a));
        }
      x += w;
    }
  for (int x = 104; x < 297; x += 38) {
    c.box(x - 1, 21, 4, 46, ink);
    c.box(x + 2, 21, 1, 46, wood);
  }
  c.box(102, 21, 196, 3, wood);
  c.box(102, 24, 196, 2, ink);
  c.box(101, 66, 198, 4, wood);
  c.box(99, 65, 202, 1, light);
  c.box(100, 70, 200, 2, shadow);
}
void pendant(Canvas &c, int x) {
  c.box(x - 1, 21, 2, 13, ink);
  c.box(x - 3, 31, 6, 4, wood);
  for (int i = 0; i < 6; i++)
    c.box(x - 4 - i, 34 + i, 9 + 2 * i, 1, i < 4 ? oak : light);
  c.box(x - 10, 40, 21, 2, gold);
  c.box(x - 5, 42, 11, 2, white);
  c.box(x - 2, 44, 5, 1, gold);
}
void room(Canvas &c, unsigned tick, bool online, bool open) {
  c.box(0, 0, W, 81, rgb(0x64343a));
  for (int j = 0; j < 7; ++j)
    for (int x = -(j % 2) * 15; x < W; x += 29) {
      int y = 22 + 8 * j;
      c.box(x, y, 28, 7, hash(j * 97 + x) % 3 ? rgb(0x753d3c) : rgb(0x83423e));
      c.box(x + 3, y + 1, 9, 1, rgb(0x944d42));
    }
  c.box(0, 73, W, 6, shadow);
  c.box(0, 73, W, 1, oak);
  for (int y = 79; y < 215; y += 9) {
    c.box(0, y, W, 9, wine);
    for (int x = -int(hash(y) % 56); x < 400; x += 57) {
      auto r = hash(y * 211 + x);
      c.box(x, y, 56, 8, r & 8 ? rgb(0x60343b) : rgb(0x583039));
      c.box(x + 2, y + 1, 52, 1, rgb(0x703c3c));
      c.box(x + int(r % 30), y + 5, 12, 1, wine);
      c.dot(x + 3, y + 4, wine);
    }
  }
  city(c, tick);
  shelf(c, 52, 45, 11);
  shelf(c, 305, 39, 17);
  c.box(8, 25, 38, 54, shadow);
  c.frame(9, 26, 36, 53, oak);
  c.box(11, 28, 32, 51, open ? ink : wood);
  if (!open) {
    c.frame(13, 30, 28, 46, light);
    c.box(15, 32, 24, 20, shadow);
    c.box(16, 33, 22, 18, slate);
    c.text(19, 39, ">_", gold);
    c.frame(15, 55, 24, 19, wine);
    c.box(36, 57, 3, 2, gold);
  } else {
    c.box(11, 28, 7, 51, oak);
    c.box(20, 32, 20, 43, slate);
    c.box(20, 71, 20, 5, wood);
  }
  // Wall clock, framed mountain print and clambering ivy.
  for (int y = -10; y <= 10; y++) {
    int r = abs(y) > 8 ? 5 : abs(y) > 6 ? 8 : 10;
    c.box(362 - r, 38 + y, 2 * r + 1, 1, shadow);
    c.box(364 - r, 38 + y, 2 * r - 3, 1, abs(y) > 8 ? oak : paper);
  }
  c.box(362, 32, 1, 7, ink);
  for (int i = 0; i < 5; i++)
    c.dot(362 + i, 38 + i, ink);
  c.box(376, 26, 21, 28, shadow);
  c.box(378, 28, 17, 24, paper);
  c.box(379, 29, 15, 22, slate);
  c.box(388, 32, 4, 4, gold);
  for (int i = 0; i < 11; i++)
    c.box(384 - i / 2, 40 + i, 1 + i, 1, i < 3 ? paper : green);
  c.box(350, 59, 42, 3, wood);
  c.box(350, 59, 42, 1, light);
  pot(c, 357, 59);
  pot(c, 308, 69, 1);
  pot(c, 47, 78);
  pot(c, 385, 79);
  const Pixel catp[] = {ink, wood, light, white, paper, oak, red};
  c.sprite(246, 56 + (tick / 1800) % 2, cat, catp);
  c.box(241, 62, 8, 2, light);
  c.box(239, 61 + (tick / 800) % 2, 3, 2, oak);
  for (int x : {99, 299}) {
    for (int i = 0; i < 21; i++) {
      int k = x + ((i / 4) % 2);
      c.dot(k, 25 + i, pine);
      if (i % 3 == 1) {
        c.box(k + (i % 2 ? 1 : -3), 25 + i, 3, 2, i & 2 ? green : lime);
      }
    }
  }
  if (online) {
    pendant(c, 134);
    pendant(c, 267);
  } else {
    c.box(134, 21, 1, 16, shadow);
    c.box(267, 21, 1, 16, shadow);
  }
}
struct Style {
  Pixel shade, hair, shine, skin, cheek, shirt, seam;
};
constexpr Style looks[] = {{rgb(0x44263a), rgb(0xb64432), rgb(0xf47e40), rgb(0xffcc92),
                            rgb(0xce7354), rgb(0x3e9f98), pine},
                           {rgb(0x2b192e), rgb(0x503053), rgb(0x9a5b81), rgb(0xed975c),
                            rgb(0xb35546), rgb(0xe39739), wood},
                           {rgb(0x814032), rgb(0xef9c45), rgb(0xffdc79), rgb(0xffdaa3),
                            rgb(0xe18160), rgb(0xb45872), rgb(0x79385a)},
                           {rgb(0x171624), rgb(0x36314d), rgb(0x595172), rgb(0xb9694b),
                            rgb(0x8c4140), rgb(0x7363be), rgb(0x443678)},
                           {rgb(0x49465f), rgb(0xb2a5b1), rgb(0xffe7cb), rgb(0xefaa78),
                            rgb(0xbf6954), rgb(0x668f53), pine},
                           {rgb(0x1e243e), rgb(0x335070), rgb(0x54aaa6), rgb(0xffc795),
                            rgb(0xd6855e), rgb(0xdb644b), rgb(0x952f42)}};
void mug(Canvas &c, int x, int y, Pixel p, int steam) {
  c.frame(x + 3, y - 5, 4, 4, p);
  c.box(x - 2, y - 6, 6, 6, p);
  c.box(x - 1, y - 6, 4, 1, wood);
  c.box(x - 2, y - 1, 6, 1, slate);
  if (steam >= 0)
    for (int i = 0; i < 5; i++)
      c.dot(x + ((i + steam) / 2) % 2, y - 8 - i, faded);
}
void person(Canvas &c, int x, int y, int k, State s, unsigned tick, bool walk, bool left = false) {
  const auto &l = looks[k];
  const Pixel p[] = {ink,           l.shade, l.hair, l.shine, l.skin, l.cheek,
                     rgb(0xeb7963), l.shirt, l.seam, paper,   white};
  int f = (tick / 135) % 4;
  bool idle = s == State::Idle || s == State::Unknown, coffee = idle && (tick / 2400) % 3 == 1;
  int bob = walk ? f % 2 : int((tick / 990 + k) % 2);
  if (walk) {
    c.box(x - 9, y - 1, 19, 2, shadow);
    c.sprite(x - 7, y - 5, boots[f], p, left);
  }
  int head = y - 35 - bob + (s == State::Error ? 2 : 0);
  c.sprite(x - 9, y - 16, hoodie, p, left);
  if (k == 1 || k == 4) {
    c.box(x - 11, head - 3, 10, 8, l.shade);
    c.box(x - 10, head - 4, 8, 6, l.hair);
    c.box(x - 8, head - 4, 5, 1, l.shine);
  }
  c.sprite(x - 12, head, face, p, left);
  c.sprite(x - 12, head - 2, k % 3 == 0 ? curls : k % 3 == 1 ? fringe : crop, p, left);
  int eye = head + 11 + (s == State::Reading);
  bool blink = tick && ((tick / 160 + k * 4) % 25 == 0 || (idle && !coffee) || (s == State::Done));
  for (int i : {0, 7}) {
    int ex = x + (left ? -10 : -1) + i;
    if (k == 2 || k == 4) {
      c.frame(ex - 2, eye - 2, 6, 6, ink);
      c.dot(ex - 1, eye - 1, white);
      c.box(x + 2, eye, 2, 1, ink);
    }
    c.box(ex, eye + blink, blink ? 3 : 2, blink ? 1 : 3, ink);
    if (s == State::Error)
      c.box(ex, eye - 2, 3, 1, ink);
    c.box(ex - 1, eye + 4, 3, 1, p[6]);
  }
  c.box(x + (left ? -6 : 2), eye + 5, 2, s == State::Error ? 2 : 1,
        s == State::Waiting ? ink : p[5]);
  if (k == 0 || k == 5) {
    c.box(x - 11, head + 6, 3, 8, ink);
    c.box(x - 10, head + 2, 2, 5, paper);
    c.box(x - 8, head, 3, 3, paper);
    c.box(x - 11, head + 9, 6, 7, ink);
    c.box(x - 10, head + 10, 4, 5, l.shirt);
    c.box(x - 9, head + 11, 1, 3, white);
  }
  if (k == 3) {
    c.box(x - 12, head + 3, 24, 5, oak);
    c.box(x - 10, head + 1, 18, 4, light);
    c.box(x - 7, head - 1, 12, 2, oak);
    c.box(x + 5, head + 6, 10, 2, amber);
  }
  if (walk) {
    c.sprite(x - 8, y - 12 + f % 2, hands[f % 3], p, left);
    return;
  }
  if (s == State::Waiting || s == State::Done || s == State::Error) {
    int top = y - (s == State::Done ? 31 + 2 * (f % 2) : 27);
    c.box(x - 16, top, 6, y - 9 - top, l.seam);
    c.box(x - 15, top, 4, y - 11 - top, l.shirt);
    c.box(x - 16, top - 5, 5, 6, l.skin);
    c.box(x - 17, top - 4, 1, 3, l.cheek);
    c.box(x - 14, top - 7, 2, 3, l.skin);
    if (s == State::Done) {
      c.box(x + 10, top, 5, y - 9 - top, l.shirt);
      c.box(x + 10, top - 5, 5, 6, l.skin);
    }
  } else if (s == State::Reading) {
    c.box(x + 1, y - 16, 11, 13, paper);
    for (int b = 0; b < 4; b++)
      c.box(x + 3, y - 14 + 2 * b, 6 - (b % 2), 1, wood);
    c.sprite(x - 6, y - 9, hands[0], p);
  } else if (coffee)
    mug(c, x + 4, y - 13, paper, f);
  else if (s == State::Thinking || s == State::Testing) {
    c.box(x + 2, y - 16, 5, 4, l.skin);
    c.box(x + 1, y - 12, 5, 6, l.shirt);
  } else if (idle) {
    c.text(x + 12, head + 2 - f, "z", paper);
  }
}
void desk(Canvas &c, int x, int y, int seat, int k, const Agent *a, bool sitting, bool hide,
          unsigned tick, bool cabin) {
  Pixel color = a ? colors[int(a->state)] : slate;
  c.box(x - 52, y + 19, 104, 10, shadow);
  c.box(x - 46, y + 26, 93, 5, shadow);
  // Chair and legs.
  for (int dx : {-46, 39}) {
    c.box(x + dx, y + 11, 8, 18, ink);
    c.box(x + dx + 2, y + 16, 4, 11, wood);
    c.box(x + dx + 2, y + 24, 4, 3, wine);
  }
  c.box(x - 25, y - 18, 12, 39, ink);
  c.box(x - 34, y - 21, 26, 35, ink);
  c.box(x - 32, y - 23, 22, 36, ink);
  c.box(x - 32, y - 20, 22, 32, slate);
  c.box(x - 29, y - 18, 17, 15, rgb(0x504158));
  c.box(x - 22, y + 18, 4, 11, ink);
  c.box(x - 31, y + 28, 21, 2, ink);
  if (sitting)
    person(c, x - 19, y + 5, k, a->state, tick, false);
  // Bevelled walnut.
  for (int i = 0; i <= 11; i++)
    c.box(x - 47 - i / 3, y + i, 95 + 2 * (i / 3), 1, i ? oak : light);
  c.box(x - 50, y + 11, 101, 13, ink);
  c.box(x - 50, y + 11, 101, 2, light);
  c.box(x - 49, y + 13, 99, 10, wood);
  c.box(x - 48, y + 14, 97, 9, wine);
  for (int i = 0; i < 18; i++) {
    auto r = hash(i + seat * 100);
    c.box(x - 46 + r % 88, y + 1 + (r >> 8) % 9, 3 + r % 4, 1, i % 4 ? wood : light);
  }
  if (cabin) {
    // Woven desk runner and a tiny candle lantern.
    c.box(x - 34, y + 1, 66, 10, rgb(0x285451));
    for (int i = -32; i <= 31; i += 3) {
      c.dot(x + i, y + 2, gold);
      c.dot(x + i, y + 9, mint);
    }
    c.box(x + 36, y - 12, 10, 15, ink);
    c.box(x + 38, y - 11, 6, 12, sitting ? light : wood);
    c.box(x + 35, y - 13, 12, 2, wood);
    c.frame(x + 39, y - 17, 4, 4, light);
    if (sitting)
      c.box(x + 40, y - 8 + (tick / 300) % 2, 2, 7, gold);
  } else {
    // Lamp, brass shade and reflected light.
    int lx = x + 46;
    c.box(lx - 5, y + 1, 10, 2, wine);
    c.box(lx, y - 20, 2, 22, ink);
    c.box(lx, y - 20, 1, 21, light);
    for (int i = 0; i < 7; i++)
      c.box(lx - i, y - 20 - i, 3, 2, wood);
    c.box(lx - 10, y - 26, 7, 4, oak);
    for (int i = 0; i < 5; i++)
      c.box(lx - 10 - i, y - 24 + i, 7 + i * 2, 1,
            i == 4   ? (sitting ? white : wood)
            : i == 2 ? light
                     : oak);
    if (sitting) {
      c.box(lx - 11, y - 19, 8, 2, gold);
      c.box(lx - 7, y + 3, 11, 1, light);
    }
  }
  // Monitor.
  c.box(x + 9, y + 2, 18, 2, shadow);
  c.box(x + 15, y - 6, 6, 9, slate);
  c.box(x + 1, y - 20, 33, 21, ink);
  c.box(x + 2, y - 21, 31, 23, ink);
  c.box(x + 2, y - 20, 31, 2, faded);
  c.box(x + 3, y - 18, 29, 16, sitting ? rgb(0x204050) : slate);
  if (sitting) {
    for (int i = 0; i < 5; i++) {
      auto r = hash((i + (a->state == State::Testing ? tick / 280 : 0)) % 9 + k);
      c.box(x + 5, y - 16 + 3 * i, 2, 1, color);
      c.box(x + 9, y - 16 + 3 * i, 4 + r % 8, 1, i % 2 ? paper : mint);
      if (i != 4)
        c.box(x + 22, y - 16 + 3 * i, 2 + r % 7, 1, i % 2 ? lilac : color);
    }
    c.dot(x + 30, y, color);
  } else
    c.box(x + 6, y - 16, 12, 1, rgb(0x51435d));
  // Keyboard.
  c.box(x - 19, y + 3, 25, 6, shadow);
  for (int i = 0; i < 3; i++)
    for (int j = 0; j < 8; j++)
      c.box(x - 18 + j * 3, y + 3 + i * 2, 2, 1, j == 0 ? light : i == 1 ? faded : paper);
  c.box(x - 11, y + 7, 10, 1, paper);
  c.box(x + 9, y + 5, 4, 3, slate);
  if (sitting && a->state == State::Working) {
    auto &l = looks[k];
    Pixel p[] = {ink, 0, 0, 0, l.skin, l.cheek, 0, l.shirt, l.seam};
    c.sprite(x - 26, y + 1, hands[(tick / 120) % 3], p);
    c.sprite(x - 13, y, hands[(tick / 120 + 1) % 3], p);
  }
  mug(c, x - 42, y + 6, seat % 2 ? mint : paper, sitting ? int(tick / 470) : -1);
  if (cabin) {
    c.box(x + 33, y + 4, 16, 3, wine);
    c.box(x + 34, y + 5, 14, 1, paper);
  } else if (seat % 3 == 1)
    pot(c, x + 41, y + 10, 1);
  else {
    c.box(x + 27, y + 6, 15, 4, wine);
    c.box(x + 28, y + 7, 13, 2, paper);
    c.box(x + 29, y + 4, 15, 2, books[seat]);
  }
  if (a) {
    nameplate(c, x, y + 13, *a, hide);
    if (sitting || a->state == State::Waiting || a->state == State::Error)
      badge(c, x + 3, y - 37, a->state, tick);
  } else {
    c.box(x - 9, y + 16, 19, 4, wood);
    c.box(x - 6, y + 17, 13, 1, oak);
  }
}
} // namespace
void humanPortrait(Canvas &c, int x, int y, int k, unsigned tick) {
  person(c, x, y, k, State::Working, tick, false);
}
void nameplate(Canvas &c, int x, int y, const Agent &a, bool hide) {
  Pixel color = colors[int(a.state)];
  c.box(x - 49, y, 99, 11, ink);
  if (a.inferred || a.state == State::Done)
    c.text(x - 48, y + 2, a.state == State::Done ? "+" : "~", color);
  else
    c.box(x - 47, y + 2, 3, 7, color);
  c.text(x - 41, y + 2, hide ? "Private" : a.project, paper, 1, 9);
  char t[16];
  duration(t, sizeof t, a.seconds);
  c.text(x + 16, y + 2, t, color);
}
void badge(Canvas &c, int x, int y, State s, unsigned tick) {
  if (s != State::Waiting && s != State::Error && s != State::Done)
    return;
  Pixel color = colors[int(s)];
  y -= int((tick / 550) % 2);
  c.box(x - 7, y - 1, 15, 14, ink);
  c.box(x - 6, y, 13, 12, color);
  c.box(x - 3, y + 12, 4, 2, color);
  c.dot(x - 3, y + 14, color);
  c.text(x - 2, y + 2, s == State::Done ? "+" : s == State::Error ? "x" : "!", ink);
}
void App::office(Canvas &c) const {
  unsigned tick = anim();
  int walker = -1, progress = 0;
  bool out = false;
  for (int i = page * 6; i < std::min(world.count, page * 6 + 6); i++) {
    auto &m = moves[i];
    if (settings.motion && m.entering && now >= m.arrive) {
      walker = i;
      progress = now - m.arrive;
    }
    if (settings.motion && m.leaving && now >= m.finish + 900) {
      out = true;
      walker = i;
      progress = 2399 - int(now - m.finish - 900);
    }
  }
  bool cabin = settings.scene == Scene::Lodge;
  (cabin ? lodge : room)(c, tick, online, walker >= 0 && progress < 330);
  // Alternate routes use the gap between the first two columns.
  for (int row = 0; row < 2; row++) {
    if (walker >= 0) {
      int col = walker % 3, aisle = walker % 6 / 3;
      int dest = 50 + 131 * col, via = aisle ? 134 : dest;
      int len = via - 27 + aisle * 72 + abs(dest - via) + 40;
      int distance = progress * len / 2400;
      int x = 27, y = 75;
      auto travel = [&](int &v, int end) {
        int n = std::min(distance, abs(end - v));
        v += end > v ? n : -n;
        distance -= n;
      };
      travel(x, via);
      travel(y, 75 + aisle * 72);
      travel(x, dest);
      travel(y, 115 + aisle * 72);
      if (row == (y > 110 && aisle ? 1 : 0))
        person(c, x, y, (moves[walker].look + settings.cast) % 6, State::Working, tick, true,
               out ^ (aisle && col == 0 && y >= 147));
    }
    for (int col = 0; col < 3; col++) {
      int n = row * 3 + col, i = page * 6 + n;
      auto &m = moves[i];
      Agent a = world.agents[i];
      bool used = i < world.count;
      if (used)
        a.seconds = runtime(a);
      bool sitting = used && (!settings.motion || !m.entering) &&
                     (a.state != State::Done || (m.leaving && now < m.finish + 900));
      desk(c, 69 + 131 * col, 110 + 72 * row, n, (m.look + settings.cast) % 6, used ? &a : nullptr,
           sitting, settings.privacy, tick, cabin);
    }
  }
  if (!online) {
    // After hours, cool the walls and floor while the city stays awake.
    for (int y = 21; y < 214; y++)
      for (int x = 0; x < W; x++) {
        if (y < 65 && (cabin ? (x > 52 && x < 329) : (x > 104 && x < 296)))
          continue;
        auto &p = c.pixels[y][x];
        p = Pixel(((p & 0xf7de) >> 1) + rgb(0x080818));
      }
  }
}
} // namespace pid
