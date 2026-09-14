set(panel_source "panel.cc")
set(panel_deps "")
if(PAPERPLANE_NOTE4)
  set(panel_source "panel_note4.cc")
  set(panel_deps zectrix_epd)
endif()
idf_component_register(SRCS "${CMAKE_CURRENT_LIST_DIR}/../generated/assets.cc" "main.cc" "memo_store.cc" "memo_storage_esp.cc" "weather.cc" "network.cc" "${panel_source}" "canvas.cc"
 INCLUDE_DIRS "." "../generated"
 REQUIRES esp_http_client mbedtls esp_partition lwip zectrix_epd zectrix_board esp_driver_spi esp_driver_usb_serial_jtag esp_wifi esp_event esp_netif nvs_flash bt json mbedtls esp_timer esp_hw_support)
target_compile_features(${COMPONENT_LIB} PUBLIC cxx_std_17)
if(PAPERPLANE_NOTE4)
  target_compile_definitions(${COMPONENT_LIB} PRIVATE PAPERPLANE_NOTE4=1)
endif()
