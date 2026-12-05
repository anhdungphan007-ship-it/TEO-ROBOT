idf_component_register(SRCS "main.cpp" "network.cpp" "web.cpp" "lab_web.cpp" "vehicle_service.cpp" "ota.cpp" "settings.cc" "hardware_test.cpp" "xiaozhi_test.cpp" "auto_ota.cpp" "secure_http.cpp" "speaker.cpp"
 INCLUDE_DIRS "." REQUIRES mdns esp_http_client teo_opus esp_websocket_client esp-tls robot vehicle esp_driver_spi esp_driver_i2s esp_driver_ledc nvs_flash esp_wifi esp_netif esp_event esp_http_server app_update esp_timer esp_psram esp_driver_gpio esp_system json mbedtls esp_partition spi_flash
 EMBED_TXTFILES "dashboard.html" "ota_public.pem" "hardware.html")


