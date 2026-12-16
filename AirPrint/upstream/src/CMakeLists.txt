idf_component_register(SRCS "main.c" "usb_printer.c" "wifi.c"
                       INCLUDE_DIRS "."
                       REQUIRES usb airprint printers esp_timer esp_wifi esp_netif nvs_flash mdns esp_driver_uart)
