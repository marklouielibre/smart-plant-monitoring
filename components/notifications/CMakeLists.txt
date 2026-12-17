idf_component_register(SRCS "notifications.c"
                       INCLUDE_DIRS "." "../../include"
                       REQUIRES esp_http_client mbedtls monitoring wifi_manager esp-tls)
