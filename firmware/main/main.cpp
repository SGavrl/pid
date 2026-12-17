// Waveshare ESP32-S3-Touch-LCD-4.3B-BOX, 800x480 only. See docs/board.md.
#include "display.hpp"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/usb_serial_jtag.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_ops.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "protocol.hpp"
#include <new>

namespace {
using namespace pid;
esp_lcd_panel_handle_t panel;
i2c_master_dev_handle_t gt, outputs;
QueueHandle_t touches, preferences;
nvs_handle_t storage;
App app;
Settings initialSettings;
Receiver rx;
struct Touch {
  int x, y;
  bool down;
};
struct Preferences {
  Settings settings;
  bool sleep;
};
uint64_t ms() {
  return esp_timer_get_time() / 1000;
}
void initRGB() {
  // The 800x480 branch from Waveshare's 08_lvgl_Porting RGB port.
  esp_lcd_rgb_panel_config_t cfg{};
  cfg.clk_src = LCD_CLK_SRC_DEFAULT;
  auto &t = cfg.timings;
  t.pclk_hz = 16000000;
  t.h_res = 800;
  t.v_res = 480;
  t.hsync_pulse_width = t.vsync_pulse_width = 4;
  t.hsync_back_porch = t.vsync_back_porch = 8;
  t.hsync_front_porch = t.vsync_front_porch = 8;
  t.flags.pclk_active_neg = 1;
  cfg.data_width = 16;
  cfg.bits_per_pixel = 16;
  cfg.num_fbs = 1;
  cfg.bounce_buffer_size_px = 800 * 10;
  cfg.dma_burst_size = 64;
  cfg.hsync_gpio_num = 46;
  cfg.vsync_gpio_num = 3;
  cfg.de_gpio_num = 5;
  cfg.pclk_gpio_num = 7;
  cfg.disp_gpio_num = -1;
  const int pins[] = {14, 38, 18, 17, 10, 39, 0, 45, 48, 47, 21, 1, 2, 42, 41, 40};
  memcpy(cfg.data_gpio_nums, pins, sizeof pins);
  cfg.flags.fb_in_psram = 1;
  ESP_ERROR_CHECK(esp_lcd_new_rgb_panel(&cfg, &panel));
  ESP_ERROR_CHECK(esp_lcd_panel_init(panel));
}
void flush(lv_disp_drv_t *driver, const lv_area_t *area, lv_color_t *data) {
  // RGB panel copies synchronously to its PSRAM framebuffer. Scanout is continuous.
  ESP_ERROR_CHECK(
      esp_lcd_panel_draw_bitmap(panel, area->x1, area->y1, area->x2 + 1, area->y2 + 1, data));
  lv_disp_flush_ready(driver);
}
void initTouch() {
  i2c_master_bus_config_t cfg{};
  cfg.i2c_port = I2C_NUM_0;
  cfg.sda_io_num = GPIO_NUM_8;
  cfg.scl_io_num = GPIO_NUM_9;
  cfg.clk_source = I2C_CLK_SRC_DEFAULT;
  cfg.glitch_ignore_cnt = 7;
  cfg.flags.enable_internal_pullup = 1;
  i2c_master_bus_handle_t bus;
  ESP_ERROR_CHECK(i2c_new_master_bus(&cfg, &bus));
  auto add = [&](uint8_t addr) {
    i2c_device_config_t d{};
    d.dev_addr_length = I2C_ADDR_BIT_LEN_7;
    d.device_address = addr;
    d.scl_speed_hz = 400000;
    i2c_master_dev_handle_t h;
    ESP_ERROR_CHECK(i2c_master_bus_add_device(bus, &d, &h));
    return h;
  };
  auto mode = add(0x24);
  outputs = add(0x38);
  gt = add(0x5d);
  ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_4, GPIO_MODE_OUTPUT));
  uint8_t data = 1;
  ESP_ERROR_CHECK(i2c_master_transmit(mode, &data, 1, 50));
  data = 0x2c;
  ESP_ERROR_CHECK(i2c_master_transmit(outputs, &data, 1, 50));
  vTaskDelay(pdMS_TO_TICKS(100));
  ESP_ERROR_CHECK(gpio_set_level(GPIO_NUM_4, 0));
  vTaskDelay(pdMS_TO_TICKS(100));
  data = 0x2e;
  ESP_ERROR_CHECK(i2c_master_transmit(outputs, &data, 1, 50));
  vTaskDelay(pdMS_TO_TICKS(200));
  ESP_ERROR_CHECK(gpio_set_direction(GPIO_NUM_4, GPIO_MODE_INPUT));
}
void inputs(void *) {
  Touch current{};
  Preferences pending{initialSettings, false};
  bool ignoreUntilRelease = false;
  Settings stored = pending.settings;
  bool dark = false;
  uint64_t saveAt = 0;
  while (true) {
    const uint8_t addr[] = {0x81, 0x4e, 0};
    uint8_t b[9];
    if (i2c_master_transmit_receive(gt, addr, 2, b, sizeof b, 15) == ESP_OK && (b[0] & 0x80)) {
      auto n = b[0] & 15;
      int x = b[2] | b[3] << 8, y = b[4] | b[5] << 8;
      if (n == 0) {
        if (current.down) {
          current.down = false;
          // Release is an edge. Do not discard it when the UI falls behind.
          xQueueSend(touches, &current, portMAX_DELAY);
        }
        ignoreUntilRelease = false;
      } else if (n != 1 || x >= 800 || y >= 480) {
        // Do not interpret the last finger of a multi-touch gesture as a tap.
        if (current.down) {
          current = {-1, -1, false};
          xQueueSend(touches, &current, portMAX_DELAY);
        }
        ignoreUntilRelease = true;
      } else if (!ignoreUntilRelease && (!current.down || x != current.x || y != current.y)) {
        const Touch next{x, y, true};
        // Coalesce duplicate moves. The first press and final coordinates
        // are retained even if intermediate positions are dropped.
        xQueueSend(touches, &next, current.down ? 0 : portMAX_DELAY);
        current = next;
      }
      i2c_master_transmit(gt, addr, sizeof addr, 15);
    }
    if (xQueueReceive(preferences, &pending, 0) == pdTRUE)
      saveAt = ms() + 1500;
    if (pending.sleep != dark) {
      uint8_t bits = pending.sleep ? 0x2a : 0x2e;
      if (i2c_master_transmit(outputs, &bits, 1, 30) == ESP_OK)
        dark = pending.sleep;
    }
    if (saveAt && ms() >= saveAt && storage) {
      saveAt = 0;
      if (memcmp(&stored, &pending.settings, sizeof stored)) {
        if (nvs_set_blob(storage, "prefs", &pending.settings, sizeof stored) == ESP_OK &&
            nvs_commit(storage) == ESP_OK)
          stored = pending.settings;
        else
          saveAt = ms() + 30000;
      }
    }
    vTaskDelay(pdMS_TO_TICKS(16));
  }
}
void send(const char *s) {
  usb_serial_jtag_write_bytes(s, strlen(s), 0);
}
void ui(void *) {
  void *mem = heap_caps_malloc(sizeof(Display), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
  if (!mem)
    abort();
  auto display = new (mem) Display{};
  display->init(flush);
  unsigned frames = 0;
  uint64_t stamp = ms();
  bool dark = false;
  while (true) {
    auto begin = esp_timer_get_time();
    auto t = ms();
    char bytes[1024];
    // A full legal 24-session batch is over 3 KiB. Bound the work per
    // frame and allow extra reads when the driver ring wraps.
    for (int chunk = 0; chunk < 5; ++chunk) {
      int n = usb_serial_jtag_read_bytes(bytes, sizeof bytes, 0);
      if (n <= 0)
        break;
      for (int i = 0; i < n; i++)
        rx.feed(app, bytes[i], t, send);
    }
    rx.poll(app, t);
    app.tick(t);
    Touch sample;
    while (xQueueReceive(touches, &sample, 0) == pdTRUE)
      app.touch(sample.x, sample.y, sample.down);
    if (app.changed || app.sleeping != dark) {
      Preferences prefs{app.settings, app.sleeping};
      xQueueOverwrite(preferences, &prefs);
      app.changed = false;
      dark = prefs.sleep;
    }
    display->refresh(app);
    ++frames;
    auto elapsed = esp_timer_get_time() - begin;
    if (t - stamp >= 1000) {
      app.metrics = {
          unsigned(frames * 1000 / (t - stamp)),
          unsigned(elapsed),
          unsigned(heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          unsigned(heap_caps_get_free_size(MALLOC_CAP_SPIRAM)),
          unsigned(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT)),
          unsigned(uxQueueMessagesWaiting(touches))};
      stamp = t;
      frames = 0;
    }
    vTaskDelay(pdMS_TO_TICKS(std::max(1, 40 - int(elapsed / 1000))));
  }
}
} // namespace
extern "C" void app_main() {
  initRGB();
  initTouch();
  usb_serial_jtag_driver_config_t usb{512, 8192};
  ESP_ERROR_CHECK(usb_serial_jtag_driver_install(&usb));
  if (nvs_flash_init() == ESP_OK && nvs_open("pid", NVS_READWRITE, &storage) == ESP_OK) {
    Settings saved{};
    size_t len = sizeof saved;
    if (nvs_get_blob(storage, "prefs", &saved, &len) == ESP_OK &&
        (len == sizeof saved || len == offsetof(Settings, face) ||
         len == offsetof(Settings, scene)) &&
        saved.valid()) {
      app.settings = saved;
      app.startScreen();
    }
  }
  initialSettings = app.settings;
  touches = xQueueCreate(12, sizeof(Touch));
  preferences = xQueueCreate(1, sizeof(Preferences));
  if (!touches || !preferences)
    abort();
  if (xTaskCreatePinnedToCore(inputs, "touch", 4096, nullptr, 3, nullptr, 0) != pdPASS ||
      xTaskCreatePinnedToCore(ui, "office", 16384, nullptr, 4, nullptr, 1) != pdPASS)
    abort();
}
