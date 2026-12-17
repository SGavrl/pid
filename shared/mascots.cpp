#include "../assets/pods.hpp"
#include "scenes.hpp"
namespace pid {
namespace {
constexpr Pixel navy = rgb(0x171633), panel = rgb(0x222445), glass = rgb(0x343958),
                blush = rgb(0xff8394), ice = rgb(0xc3f4ff);
// Local sprite space, so a large mascot uses the same frames as a little one.
struct Brush {
  Canvas &canvas;
  int x, y, size;
  void rect(int dx, int dy, int w, int h, Pixel col) const {
    canvas.box(x + size * dx, y + size * dy, w * size, h * size, col);
  }
  void stamp(const char *const *rows, const Pixel *pal, int dx, int dy, bool flip = false) const {
    for (int i = 0; rows[i]; ++i) {
      int n = strlen(rows[i]);
      for (int j = 0; j < n; j++)
        if (rows[i][j] != '.')
          rect(dx + (flip ? n - 1 - j : j), dy + i, 1, 1, pal[rows[i][j] - 'a']);
    }
  }
};
void face(Brush b, int k, State s, unsigned tick) {
  const auto &p = art::pods[k];
  int y = -15 + (k == 3);
  b.rect(-10, y - 1, 20, 13, p.shade);
  b.rect(-12, y + 1, 24, 9, p.shade);
  b.rect(-9, y, 18, 11, navy);
  b.rect(-11, y + 2, 22, 7, navy);
  b.rect(-10, y + 1, 20, 9, navy);
  b.rect(-8, y + 1, 15, 1, panel);
  b.rect(-9, y + 2, 4, 1, glass);
  b.rect(-10, y + 3, 2, 1, glass);
  auto glow = s == State::Waiting ? amber : s == State::Error ? red : p.led;
  bool blink = tick && (tick / 130 + 5 * k) % 31 == 0;
  int look = s == State::Reading ? int((tick / 500) % 3) - 1 : s == State::Thinking ? 1 : 0;
  for (int side : {-1, 1}) {
    int x = side * 5 + look;
    int top = y + 3 + (s == State::Reading) - (s == State::Thinking);
    if (s == State::Error) {
      for (int r = 0; r < 5; r++) {
        b.rect(x + r - 2, top + r, 1, 1, red);
        b.rect(x + 2 - r, top + r, 1, 1, red);
      }
    } else if (s == State::Done) {
      b.rect(x - 1, top, 3, 1, glow);
      b.rect(x - 2, top + 1, 1, 2, glow);
      b.rect(x + 2, top + 1, 1, 2, glow);
    } else if (s == State::Idle || blink || s == State::Unknown) {
      b.rect(x - 2, top + 3, 4, 1, glow);
    } else {
      b.rect(x - 1, top, 3, 5, glow);
      b.rect(x - 1, top, 2, 2, paper);
      if (s == State::Waiting)
        b.rect(x - 1, top - 1, 3, 1, glow);
    }
    b.rect(side * 8 - 1, y + 7, 2, 1, blush);
  }
  if (s == State::Error || s == State::Waiting || s == State::Unknown)
    b.rect(-1, y + 7, 2, 2, glow);
  else {
    b.rect(-2, y + 6, 1, 1, glow);
    b.rect(1, y + 6, 1, 1, glow);
    b.rect(-1, y + 7, 2, 1, glow);
  }
}
} // namespace
void mascot(Canvas &c, int x, int y, int k, State s, unsigned tick, int scale) {
  using namespace art;
  auto &p = pods[k];
  int f = (tick / 150 + k) % 8;
  int lift = tick ? hover[f] : 0;
  if (s == State::Idle || s == State::Unknown)
    lift = 1;
  if (s == State::Done && tick)
    lift = 2 * hover[(tick / 80) % 8] - 1;
  if (s == State::Error && tick && f < 2)
    x += scale * (f == 0 ? -1 : 1);
  Brush b{c, x, y + scale * lift, scale};
  Pixel pal[] = {navy, p.shade, p.mid, p.sun, p.shine, blush};
  int beat = tick ? (tick / 120 + k) % 2 : 0;
  if (k == 0) {
    b.stamp(sprig, pal, -7 + int(tick / 600 % 2), -28, tick / 600 % 2);
  } else if (k == 1) {
    Pixel wingPal[] = {navy, 0, 0, 0, paper, ice};
    b.stamp(wing, wingPal, 10, -20 + beat * 3);
    b.stamp(wing, wingPal, -19, -20 + beat * 3, true);
    for (int i : {-1, 1}) {
      b.rect(6 * i, -24, 1, 6, p.shade);
      b.rect(6 * i - 1, -26, 3, 3, p.shade);
      b.rect(6 * i - (i > 0), -26, 2, 2, p.sun);
    }
  } else if (k == 2) {
    b.stamp(ear, pal, 5, -25);
    b.stamp(ear, pal, -13, -25, true);
    b.rect(11, -7, 9, 4, navy);
    b.rect(17, -11 + beat, 4, 7, navy);
    b.rect(13, -6, 7, 2, p.mid);
    b.rect(18, -10 + beat, 2, 5, p.sun);
    b.rect(18, -10 + beat, 2, 2, p.shine);
  } else if (k == 3) {
    for (int i : {-1, 1}) {
      int claw = i > 0 ? beat * 3 : 3 - beat * 3;
      b.rect(17 * i - 2, -12, 4, 8, navy);
      b.rect(17 * i - 1, -11, 2, 6, p.mid);
      b.stamp(pincer, pal, 18 * i - 4, -17 - claw, i > 0);
    }
  } else if (k == 4) {
    b.stamp(fin, pal, 12, -16 + beat, true);
    b.rect(12, -10 + beat, 6, 5, p.mid);
    auto &j = jets[tick / 170 % 6];
    b.rect(-1, -21 - j[0], 2, j[0] + 2, ice);
    for (int i : {-1, 1})
      if (j[2])
        b.rect(i * j[2], -22 - j[1], 2, 2, ice);
  } else {
    b.stamp(floppy, pal, -11, -29 + beat);
    b.stamp(floppy, pal, 5, -29 - beat, true);
  }
  for (int i : {-1, 1}) {
    if (k == 1)
      continue;
    int leg = s == State::Working && i == 1 ? beat : 0;
    b.rect(i * 8 - 3, -5, 6, 6 + leg, navy);
    b.rect(i * 8 - 2, -3, 4, 3 + leg, p.mid);
  }
  for (int row = 0; row < 23; row++) {
    int half = contours[k][row], dy = row - 22;
    if (!half)
      continue;
    b.rect(-half, dy, 2 * half, 1, navy);
    if (!dy || half < 5 || !contours[k][std::max(0, row - 1)])
      continue;
    b.rect(1 - half, dy, 2 * half - 2, 1, row < 19 ? p.mid : p.shade);
    if (row < 16)
      b.rect(1 - half, dy, 2 * half - 4, 1, p.sun);
    if (row < 9)
      b.rect(2 - half, dy, 2 * half - 7, 1, p.shine);
    if (k == 1 && (row == 9 || row == 10 || row == 15 || row == 16))
      b.rect(-half + 1, dy, 2 * half - 2, 1, rgb(0x844735));
    if (k == 4 && row >= 17 && row <= 20)
      b.rect(-half + 2, dy, 2 * half - 4, 1, ice);
  }
  if (k == 2)
    for (int i : {-3, 0, 3})
      b.rect(i, -19, 1, i ? 2 : 3, p.mid);
  if (k == 0) {
    b.rect(-1, -24, 2, 4, p.mid);
    b.rect(-7, -17, 3, 1, paper);
    b.rect(-6, -18, 3, 1, paper);
  }
  if (k == 5) {
    b.rect(7, -21, 2, 6, amber);
    b.rect(5, -19, 6, 2, amber);
    b.rect(7, -19, 2, 2, paper);
  }
  face(b, k, s, tick);
  if (s == State::Working || s == State::Reading) {
    for (int i : {-1, 1}) {
      int dy = -5 + (i == 1 ? beat : 1 - beat);
      b.rect(i * 9 - 3, dy, 6, 4, navy);
      b.rect(i * 9 - 2, dy, 4, 3, p.shine);
    }
  }
}
} // namespace pid
