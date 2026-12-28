if(VEGA_SPECTRE_HEADLESS)
    idf_component_register(SRCS "spectre_headless.cpp" "spectre_wifi.cpp" "network.cpp" "memory.cpp"
        INCLUDE_DIRS "../include"
        REQUIRES esp_wifi esp_netif esp_event nvs_flash esp_timer esp_psram esp_driver_uart lwip)
    target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)
    return()
endif()

idf_component_register(SRCS "main.cpp" "spectre_wifi.cpp" "mouse_input.cpp" "bluetooth.cpp" "console_theme.cpp" "memory.cpp" "startup.cpp" "native_apps.cpp" "basic_app.cpp" "../src/hb_basic.cpp" "workspace_apps.cpp" "media_apps.cpp" "arcade_apps.cpp" "../src/workspace_files.cpp" "../src/media_core.cpp" "../src/arcade.cpp" "productivity_apps.cpp" "../src/productivity.cpp" "paint.cpp" "../src/app_core.cpp" "../src/pilot_files.cpp" "../src/unix_shell.cpp" "storage.cpp" "network.cpp" "net_tools.cpp" "peer_terminal.cpp" "burrows.cpp" "reversi_app.cpp" "../src/reversi.cpp" "remote.cpp" "remote_tls.cpp" "psram_lab.cpp" "tessera_vega.cpp" "../apps/tesseragrid/tessera_app.cpp" "../src/protocol.cpp" EMBED_FILES "../apps/hb_basic/basic-ram.bin" INCLUDE_DIRS "../include" "../apps/tesseragrid" REQUIRES bt spi_flash esp_hw_support mbedtls lwip esp_psram esp_wifi esp_netif esp_event nvs_flash esp_timer fabgl fatfs esp_driver_uart esp_driver_spi esp_driver_sdspi sdmmc)
target_compile_features(${COMPONENT_LIB} PRIVATE cxx_std_17)

if(VEGA_DIAGNOSTIC)
    target_sources(${COMPONENT_LIB} PRIVATE diagnostic.cpp vnc_lab.cpp)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VEGA_DIAGNOSTIC=1)
endif()

if(VEGA_VIDEO_PROFILE STREQUAL "productivity")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VEGA_VIDEO_PROFILE=1)
elseif(VEGA_VIDEO_PROFILE STREQUAL "professional")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VEGA_VIDEO_PROFILE=2)
elseif(VEGA_VIDEO_PROFILE STREQUAL "monochrome")
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VEGA_VIDEO_PROFILE=3)
else()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE VEGA_VIDEO_PROFILE=0)
endif()
