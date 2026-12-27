set(module_name "miniaudioplugin")

# Bundled miniaudio 0.11.26 (public domain or MIT-0) and
# stb_vorbis 1.22 (public domain or MIT)
add_library(${module_name} ${QLC_PLUGIN_TYPE})
target_sources(${module_name} PRIVATE
    audiodecoder_miniaudio.cpp audiodecoder_miniaudio.h
    miniaudio_impl.c
    miniaudio/miniaudio.h
)

target_include_directories(${module_name} PRIVATE
    ../../src
)

# Only the decoding part of miniaudio is needed
target_compile_definitions(${module_name} PRIVATE
    MA_NO_DEVICE_IO
    MA_NO_THREADING
    MA_NO_ENCODING
    MA_NO_GENERATION
    MA_NO_RESOURCE_MANAGER
    MA_NO_NODE_GRAPH
    MA_NO_ENGINE
)

target_link_libraries(${module_name} PRIVATE
    Qt${QT_MAJOR_VERSION}::Core
    Qt${QT_MAJOR_VERSION}::Gui
)

if(IOS)
    # The base classes are already in the application,
    # since the plugin is statically linked into it
    target_compile_definitions(${module_name} PRIVATE QT_STATICPLUGIN)
    target_link_libraries(${module_name} PRIVATE qlcplusaudio)
else()
    target_sources(${module_name} PRIVATE
        ../../src/audiodecoder.cpp ../../src/audiodecoder.h
        ../../src/audioparameters.cpp ../../src/audioparameters.h
    )
endif()

if(ANDROID)
    target_sources(${module_name} PRIVATE
        ../../../src/androidcontent.cpp ../../../src/androidcontent.h
    )
    target_include_directories(${module_name} PRIVATE ../../../src)
endif()

install(TARGETS ${module_name}
    LIBRARY DESTINATION ${INSTALLROOT}/${AUDIOPLUGINDIR}
    RUNTIME DESTINATION ${INSTALLROOT}/${AUDIOPLUGINDIR}
    ARCHIVE DESTINATION ${INSTALLROOT}/${AUDIOPLUGINDIR}
)
