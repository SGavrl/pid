# Board record • 28141

Use only the [4.3B-BOX, SKU 28141](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B) with the 800 × 480 touch panel. The [resources](https://docs.waveshare.com/ESP32-S3-Touch-LCD-4.3B/Resources-And-Documents) link to the [BOX examples](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-4.3B/ESP32-S3-Touch-LCD-4.3B-BOX-Demo.zip) and [schematic](https://files.waveshare.com/wiki/ESP32-S3-Touch-LCD-4.3B/ESP32-S3-Touch-LCD-4.3B-Sch.pdf). Downloaded SHA-256 values respectively

    57186c266f5ed5d9cd22b80b3d3d1d19d54dec2449d7ec220c8b3abc60ee0092
    8dea13e5bc5b72fa77b7515bcb153a6ec5be5079f0079f28535eb30d808ad9c9

Reference implementation in ESP-IDF/08_lvgl_Porting/main, waveshare_rgb_lcd_port.{h,c}, lvgl_port.h (ESP_PANEL_USE_1024_600_LCD = 0), Kconfig.projbuild and bundled esp_lcd_touch_gt911. Requires IDF >=5.1 and bundles LVGL 8.4.0. We pin 5.4.2 and 8.4.0.

|Function|Wiring and settings|
|---|---|
|ST7262 RGB565 D0–4, D5–10, D11–15|B3–7 = 14,38,18,17,10 • G2–7 = 39,0,45,48,47,21 • R3–7 = 1,2,42,41,40|
|VSYNC, HSYNC, DE, PCLK|3,46,5,7 • 16 MHz falling edge • both axes pulse 4, back 8, front 8 • bounce 10 lines|
|GT911|SDA8 SCL9 400 kHz • drive IRQ4 low for 0x5D at reset, then poll 0x814E • no swap or mirrors|
|CH422G|Write 01 to 24 hex. Output port 38 hex. EXIO1 CTP_RST, 2 DISP, 3 LCD_RST, 4 SDCS. EXIO0 and 5 share board inputs. Keep the example's reset values 2C → 2E. Keep DISP enabled after startup. Brightness scales the RGB565 pixels.|
|Type C|VBUS 5 V, D− to GPIO19, D+ to 20 through zero-ohm links. Use [USB Serial/JTAG CDC](https://docs.espressif.com/projects/esp-idf/en/v5.4.2/esp32s3/api-guides/usb-serial-jtag-console.html). A CH343 datasheet link alone does not establish a bridge on this path. Leave 43/44, TF 11–13, CAN 15/16, RTC IRQ6 and other interfaces unused.|

The schematic warns about roughly 550 mA for the display and low-current ports. Use a data-capable cable and sufficiently powered PC port. Verify the delivered PCB, panel, current margin and actual USB enumeration before gifting.
