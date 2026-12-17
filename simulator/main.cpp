#include "display.hpp"
#include "protocol.hpp"
#include "scenes.hpp"
#include <SDL.h>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdlib>
#include <ctime>
#include <limits>
#include <png.h>
#include <poll.h>
#include <string>
#include <unistd.h>
using namespace pid;
static Display display;
static App app;
static Receiver linkRx;
static void reply(const char *line) {
  fputs(line, stderr);
}
static void pump(uint64_t now, bool capture = false) {
  char bytes[4096];
  // A pipeline producer may start later than the simulator. Allow one second
  // for a finite capture, while SDL always polls with a zero timeout.
  using namespace std::chrono;
  auto deadline = steady_clock::now() + seconds(1);
  pollfd input{STDIN_FILENO, POLLIN, 0};
  // Drain batched input without starving SDL on a continuously readable pipe.
  for (int reads = 0; reads < (capture ? 256 : 4); ++reads) {
    int wait = capture ? int(duration_cast<milliseconds>(deadline - steady_clock::now()).count())
                       : 0;
    if (wait < 0 || poll(&input, 1, wait) <= 0 || !(input.revents & POLLIN))
      break;
    auto n = read(STDIN_FILENO, bytes, sizeof bytes);
    if (n <= 0)
      break;
    for (int i = 0; i < n; ++i)
      linkRx.feed(app, bytes[i], now, reply);
  }
  linkRx.poll(app, now);
}
static Pixel screen[480][800];
static unsigned long long pixels;
static void flush(lv_disp_drv_t *drv, const lv_area_t *a, lv_color_t *data) {
  int w = lv_area_get_width(a);
  for (int y = a->y1; y <= a->y2; y++, data += w) {
    memcpy(screen[y] + a->x1, data, w * 2);
    pixels += w;
  }
  lv_disp_flush_ready(drv);
}
static bool save(const char *name) {
  static uint8_t data[480][800][3];
  for (int y = 0; y < 480; ++y)
    for (int x = 0; x < 800; ++x) {
      Pixel p = screen[y][x];
      auto q = data[y][x];
      q[0] = (p >> 11) * 255 / 31;
      q[1] = (p >> 5 & 63) * 255 / 63;
      q[2] = (p & 31) * 255 / 31;
    }
  png_image img{};
  img.version = PNG_IMAGE_VERSION;
  img.width = 800;
  img.height = 480;
  img.format = PNG_FORMAT_RGB;
  return png_image_write_to_file(&img, name, 0, data, 0, nullptr);
}
static unsigned long rss() {
  FILE *f = fopen("/proc/self/statm", "r");
  unsigned long pages = 0;
  if (f) {
    if (fscanf(f, "%*u%lu", &pages) != 1)
      pages = 0;
    fclose(f);
  }
  return pages * sysconf(_SC_PAGESIZE) / 1024;
}
static void desktopTime(uint64_t stamp) {
  const auto now = std::time(nullptr);
  std::tm tm{};
  if (localtime_r(&now, &tm))
    app.syncClock(tm.tm_hour * 3600 + tm.tm_min * 60 + tm.tm_sec, stamp);
}
static auto clockPrefs() {
  const auto &s = app.settings;
  return std::array<uint8_t, 5>{uint8_t(s.face), s.hour12, s.clockIdle, s.timeout, s.start};
}
template <class T> static bool number(const std::string &v, T &n) {
  auto end = v.data() + v.size();
  auto result = std::from_chars(v.data(), end, n);
  return result.ec == std::errc{} && result.ptr == end;
}
static int usage() {
  fprintf(stderr, "pid-sim [--demo "
                  "empty|one|three|six|permission|failure|completion|subagent|disconnect|overflow] "
                  "[--scene office|lodge|garden|orbit] [--view "
                  "office|terminal|stats|settings|details|scenes|saver|clock] [--clock "
                  "plain|lake|sunrise] [--time HH:MM|unset] [--at ms] [--screenshot "
                  "path.png] [--bench frames]\n");
  return 2;
}
int main(int argc, char **argv) {
  int demo = -1, frames = 0;
  bool explicitScene = false, explicitView = false, showClock = false, explicitAt = false;
  Face requested = Face::Count;
  int fixedTime = -1;
  unsigned long long at = 18000;
  const char *shot = nullptr;
  View view = View::Office;
  for (int i = 1; i < argc; i++) {
    std::string arg = argv[i];
    if (++i == argc)
      return usage();
    std::string v = argv[i];
    if (arg == "--demo") {
      demo = 0;
      while (demo < 10 && v != scenarios[demo])
        ++demo;
      if (demo == 10)
        return usage();
    } else if (arg == "--scene") {
      int k = 0;
      while (k < sceneCount && v != sceneKeys[k])
        ++k;
      if (k == sceneCount)
        return usage();
      app.settings.scene = Scene(k);
      explicitScene = true;
    } else if (arg == "--clock") {
      int k = 0;
      while (k < int(Face::Count) && v != faceKeys[k])
        ++k;
      if (k == int(Face::Count))
        return usage();
      requested = Face(k);
      showClock = true;
    } else if (arg == "--time") {
      if (v == "unset") {
        fixedTime = -2;
        continue;
      }
      if (v.size() != 5 || v[2] != ':' ||
          v.find_first_not_of("0123456789", 3) != std::string::npos ||
          v.find_first_not_of("0123456789") != 2)
        return usage();
      int hour = std::stoi(v.substr(0, 2)), minute = std::stoi(v.substr(3));
      if (hour > 23 || minute > 59)
        return usage();
      fixedTime = hour * 3600 + minute * 60;
    } else if (arg == "--at") {
      if (!number(v, at))
        return usage();
      explicitAt = true;
    } else if (arg == "--bench") {
      if (!number(v, frames) || frames <= 0)
        return usage();
    } else if (arg == "--screenshot")
      shot = argv[i];
    else if (arg == "--view") {
      explicitView = true;
      if (v == "clock") {
        showClock = true;
        continue;
      }
      const char *names[] = {"office",  "terminal", "stats", "settings",
                             "details", "scenes",   "saver"};
      int k = 0;
      while (k < 7 && v != names[k])
        ++k;
      if (k == 7)
        return usage();
      view = View(k);
    } else
      return usage();
  }
  if (at > std::numeric_limits<uint64_t>::max() - uint64_t(frames) * 40 - 60000)
    return usage();
  display.init(flush);
  bool live = !isatty(STDIN_FILENO);
  if (live && (shot || frames))
    pump(0, true);
  if (linkRx.linked && demo < 0 && !explicitAt)
    at = 7400;
  if (demo >= 0)
    app.showDemo(demo, 0);
  if (view == View::Details && !app.world.count)
    return usage();
  app.view = view;
  if (fixedTime >= 0)
    app.syncClock(fixedTime, 0);
  else if (fixedTime == -1 && app.localSeconds < 0)
    desktopTime(0);
  if (shot || frames) {
    if (requested != Face::Count)
      app.settings.face = requested;
    if (showClock)
      app.setClockVisible(true);
    linkRx.poll(app, at);
    app.tick(at);
    display.refresh(app);
    if (shot && !save(shot))
      return 1;
    if (frames) {
      auto start = std::chrono::steady_clock::now();
      auto before = rss();
      pixels = 0;
      for (int i = 0; i < frames; i++) {
        auto next = at + (i + 1ull) * 40;
        linkRx.poll(app, next);
        app.tick(next);
        display.refresh(app);
      }
      auto elapsed =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
      printf("%d frames, %.1f simulated seconds, %.1f us/frame, %.2f%% pixels flushed, RSS %lu -> "
             "%lu KiB\n",
             frames, frames * .04, 1e6 * elapsed / frames, pixels * 100. / (800. * 480 * frames),
             before, rss());
    }
    return 0;
  }
  if (SDL_Init(SDL_INIT_VIDEO) != 0) {
    fprintf(stderr, "%s\n", SDL_GetError());
    return 1;
  }
  std::string pref, clockFile;
  if (char *dir = SDL_GetPrefPath("pid", "simulator")) {
    pref = std::string(dir) + "scene";
    clockFile = std::string(dir) + "clock";
    SDL_free(dir);
    if (auto f = fopen(clockFile.c_str(), "rb")) {
      auto fields = clockPrefs();
      if (fread(fields.data(), 1, fields.size(), f) == fields.size()) {
        auto settings = app.settings;
        settings.face = Face(fields[0]);
        settings.hour12 = fields[1];
        settings.clockIdle = fields[2];
        settings.timeout = fields[3];
        settings.start = fields[4];
        if (settings.valid())
          app.settings = settings;
      }
      fclose(f);
    }
    if (!explicitScene) {
      if (auto f = fopen(pref.c_str(), "r")) {
        int k = fgetc(f) - '0';
        if (k >= 0 && k < sceneCount)
          app.settings.scene = Scene(k);
        fclose(f);
      }
    }
  }
  if (requested != Face::Count)
    app.settings.face = requested;
  if (showClock)
    app.setClockVisible(true);
  else if (!explicitView && !explicitScene)
    app.startScreen();
  auto lastClock = clockPrefs();
  uint64_t nextSync = 0;
  Scene last = app.settings.scene;
  SDL_Window *win = SDL_CreateWindow("pid  /  agent monitor", SDL_WINDOWPOS_CENTERED,
                                     SDL_WINDOWPOS_CENTERED, 800, 480, 0);
  SDL_Renderer *r = win ? SDL_CreateRenderer(win, -1, 0) : nullptr;
  SDL_Texture *t =
      r ? SDL_CreateTexture(r, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, 800, 480)
        : nullptr;
  if (!t) {
    fprintf(stderr, "%s\n", SDL_GetError());
    if (r)
      SDL_DestroyRenderer(r);
    if (win)
      SDL_DestroyWindow(win);
    SDL_Quit();
    return 1;
  }
  bool quit = false;
  unsigned count = 0, stamp = 0;
  while (!quit) {
    auto start = SDL_GetPerformanceCounter();
    auto now = SDL_GetTicks64();
    if (live)
      pump(now);
    if (fixedTime == -1 && now >= nextSync && !linkRx.linked) {
      desktopTime(now);
      nextSync = now + 1000;
    }
    app.tick(now);
    SDL_Event e;
    bool redraw = false, capture = false;
    while (SDL_PollEvent(&e)) {
      if (e.type == SDL_QUIT)
        quit = true;
      if (e.type == SDL_WINDOWEVENT) {
        redraw = true;
        if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST)
          app.px = -1;
      }
      if (e.type == SDL_MOUSEBUTTONDOWN || e.type == SDL_MOUSEBUTTONUP)
        app.touch(e.button.x, e.button.y, e.type == SDL_MOUSEBUTTONDOWN);
      if (e.type == SDL_KEYDOWN) {
        auto key = e.key.keysym.sym;
        if (key == SDLK_ESCAPE)
          quit = true;
        if (key == SDLK_F12)
          capture = true;
        if (key == SDLK_c && !e.key.repeat) {
          app.setClockVisible(!app.clockVisible);
          continue;
        }
        if (app.clockVisible) {
          if (app.editMinutes < 0 && (key == SDLK_RIGHT || key == SDLK_LEFT))
            app.cycleClock(key == SDLK_RIGHT ? 1 : -1);
          continue;
        }
        app.touched = now;
        if (key == SDLK_F2) {
          app.diagnostics = !app.diagnostics;
          ++app.revision;
        }
        if (key == SDLK_s) {
          app.view = View::Scenes;
          app.touched = now;
          app.sleeping = false;
          ++app.revision;
        }
        if (key == SDLK_RIGHT || key == SDLK_LEFT)
          app.cycle(key == SDLK_RIGHT ? 1 : -1);

        if (key >= SDLK_0 && key <= SDLK_9)
          app.showDemo(key - SDLK_0, now);
      }
    }
    if (app.settings.scene != last) {
      last = app.settings.scene;
      if (!pref.empty())
        if (auto f = fopen(pref.c_str(), "w")) {
          fputc('0' + sceneIndex(last), f);
          fclose(f);
        }
    }
    if (auto prefs = clockPrefs(); prefs != lastClock && !clockFile.empty()) {
      lastClock = prefs;
      if (auto f = fopen(clockFile.c_str(), "wb")) {
        fwrite(prefs.data(), 1, prefs.size(), f);
        fclose(f);
      }
    }
    bool drawn = display.refresh(app);
    if (capture && !app.sleeping && !save("build/capture.png"))
      fprintf(stderr, "Could not write build/capture.png\n");
    if (drawn || redraw || app.sleeping) {
      SDL_RenderClear(r);
      if (!app.sleeping) {
        SDL_UpdateTexture(t, nullptr, screen, 1600);
        SDL_RenderCopy(r, t, nullptr, nullptr);
      }
      SDL_RenderPresent(r);
    }
    count++;
    if (now - stamp >= 1000) {
      app.metrics.fps = count;
      stamp = now;
      count = 0;
    }
    app.metrics.us =
        (SDL_GetPerformanceCounter() - start) * 1000000 / SDL_GetPerformanceFrequency();
    SDL_Delay(std::max(1, 40 - int(app.metrics.us / 1000)));
  }
  SDL_DestroyTexture(t);
  SDL_DestroyRenderer(r);
  SDL_DestroyWindow(win);
  SDL_Quit();
}
