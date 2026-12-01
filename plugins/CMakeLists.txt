project(plugins)

if(IOS)
    add_compile_definitions(QT_STATICPLUGIN)
    add_subdirectory(midi)
endif()

add_subdirectory(artnet)
add_subdirectory(E1.31)
add_subdirectory(loopback)
add_subdirectory(osc)
add_subdirectory(os2l)

if(ANDROID)
    add_subdirectory(dmxusb)
    add_subdirectory(hid)
endif()

if(NOT ANDROID AND NOT IOS)
    # libusb-1.0
    pkg_check_modules(LIBUSB_1 IMPORTED_TARGET libusb-1.0)
    pkg_check_modules(LIBOLA IMPORTED_TARGET libola)
    pkg_check_modules(LIBOLASERVER IMPORTED_TARGET libolaserver)

    add_subdirectory(dmxusb)
    add_subdirectory(peperoni)
    add_subdirectory(udmx)
    add_subdirectory(midi)
    add_subdirectory(enttecwing)
    add_subdirectory(hid)
if(UNIX AND NOT APPLE)
    add_subdirectory(dmx4linux)
endif()
if(NOT WIN32)
    add_subdirectory(velleman)
endif()
if(NOT WIN32 AND NOT APPLE)
    add_subdirectory(spi)
endif()
if(UNIX AND ${LIBOLA_FOUND} AND ${LIBOLASERVER_FOUND})
    add_subdirectory(ola)
endif()

#    add_subdirectory(uart)
#    add_subdirectory(gpio)

    # service plugins are loaded only on desktop platforms
    add_subdirectory(services)
endif()
