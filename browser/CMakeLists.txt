# NeonForge fuer den Browser (WebAssembly). Bauen mit browser/build.sh
cmake_minimum_required(VERSION 3.22)
project(NeonForgeBrowser CXX C)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

set(ROOT ${CMAKE_CURRENT_SOURCE_DIR}/..)
set(M ${ROOT}/JUCE/modules)
set(MODULES
    ${M}/juce_core/juce_core.cpp ${M}/juce_core/juce_core_CompilationTime.cpp ${M}/juce_events/juce_events.cpp
    ${M}/juce_data_structures/juce_data_structures.cpp ${M}/juce_graphics/juce_graphics.cpp
    ${M}/juce_graphics/juce_graphics_Harfbuzz.cpp ${M}/juce_graphics/juce_graphics_Sheenbidi.c
    ${M}/juce_gui_basics/juce_gui_basics.cpp ${M}/juce_gui_extra/juce_gui_extra.cpp
    ${M}/juce_audio_basics/juce_audio_basics.cpp ${M}/juce_audio_devices/juce_audio_devices.cpp
    ${M}/juce_audio_formats/juce_audio_formats.cpp ${M}/juce_audio_processors/juce_audio_processors.cpp
    ${M}/juce_audio_utils/juce_audio_utils.cpp ${M}/juce_dsp/juce_dsp.cpp)

add_library(plugin OBJECT ${ROOT}/Source/PluginProcessor.cpp ${ROOT}/Source/PluginEditor.cpp ${MODULES})
target_include_directories(plugin PUBLIC ${ROOT}/Source ${M} native)

set(LIST_MODULES core events data_structures graphics gui_basics gui_extra audio_basics audio_devices audio_formats audio_processors audio_utils dsp)
foreach(mod ${LIST_MODULES})
    target_compile_definitions(plugin PUBLIC JUCE_MODULE_AVAILABLE_juce_${mod}=1)
endforeach()
target_compile_definitions(plugin PUBLIC
    LINUX=1 NDEBUG=1 JUCE_GLOBAL_MODULE_SETTINGS_INCLUDED=1 JUCE_STANDALONE_APPLICATION=0
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_ALSA=0 JUCE_JACK=0 JUCE_USE_FONTCONFIG=0 JUCE_USE_FREETYPE=1
    _NL_ADDRESS_LANG_AB=0 _NL_ADDRESS_COUNTRY_AB2=0 JUCE_USE_FLAC=0 JUCE_USE_OGGVORBIS=0 JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XSHM=0 JUCE_USE_XRENDER=0 JUCE_USE_XCURSOR=0)

target_compile_options(plugin PUBLIC -O3 -msimd128 -sUSE_FREETYPE=1 -Wno-deprecated-declarations
    -include ${CMAKE_CURRENT_SOURCE_DIR}/native/prefix.h)
add_executable(neonforge bridge.cpp)
target_link_libraries(neonforge PRIVATE plugin)
target_link_options(neonforge PRIVATE -O3 -sUSE_FREETYPE=1
    -sMODULARIZE=1 -sEXPORT_NAME=createNeonForge -sENVIRONMENT=web,worklet,node -sINITIAL_MEMORY=100663296 -sALLOW_MEMORY_GROWTH=1
    -sSTACK_SIZE=1048576 -sTEXTDECODER=1 -sFORCE_FILESYSTEM=1 -sEXIT_RUNTIME=0 -lidbfs.js
    -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,HEAPU8,HEAPF32,stringToNewUTF8,UTF8ToString,ENV
    -sEXPORTED_FUNCTIONS=_malloc,_free --no-entry)

# Klangpruefung derselben Presets wie im Plugin: node build/web/audit.js presets 0 1
add_executable(audit EXCLUDE_FROM_ALL ${ROOT}/Tests/SoundAudit.cpp)
target_link_libraries(audit PRIVATE plugin)
target_link_options(audit PRIVATE -O3 -sUSE_FREETYPE=1 -sENVIRONMENT=node -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=100663296 -sSTACK_SIZE=1048576 -sEXIT_RUNTIME=1)
