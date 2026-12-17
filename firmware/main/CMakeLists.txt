set(UI ${CMAKE_CURRENT_LIST_DIR}/../../shared)
set(LV ${CMAKE_CURRENT_LIST_DIR}/../../.deps/lvgl-8.4.0)
file(GLOB_RECURSE LV_SRC ${LV}/src/*.c)
idf_component_register(SRCS "main.cpp" ${UI}/ui.cpp ${UI}/display.cpp ${UI}/office.cpp ${UI}/scenes.cpp ${UI}/mascots.cpp ${UI}/clock.cpp ${UI}/protocol.cpp ${LV_SRC}
  INCLUDE_DIRS ${UI} ${LV}
  REQUIRES esp_lcd esp_psram esp_driver_gpio esp_driver_i2c esp_driver_usb_serial_jtag esp_timer nvs_flash)
target_compile_definitions(${COMPONENT_LIB} PUBLIC LV_CONF_INCLUDE_SIMPLE LV_KCONFIG_IGNORE)
