idf_component_register(SRCS "main.c" INCLUDE_DIRS "." REQUIRES driver esp_timer nvs_flash esp_wifi esp_event)
if(DEFINED ENV{JB_OBD})
    target_compile_definitions(${COMPONENT_LIB} PRIVATE JB_OBD=1)
    # This image has no network interface, but the USB class is still built.
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-u tud_network_recv_cb")
endif()
if(DEFINED ENV{JB_RADIO})
    target_compile_definitions(${COMPONENT_LIB} PRIVATE JB_RADIO=1)
endif()
