cmake_minimum_required(VERSION 3.22)
project(Panda86 VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

# JUCE se descarga solo. Para usar una copia local: -DJUCE_DIR=ruta
if(JUCE_DIR)
    add_subdirectory(${JUCE_DIR} JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                              GIT_TAG 8.0.15 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

set(FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND FORMATS AU)
endif()

juce_add_plugin(Panda86
    PRODUCT_NAME "PANDA 86"
    COMPANY_NAME "Panda Audio"
    BUNDLE_ID com.pandaaudio.panda86
    PLUGIN_MANUFACTURER_CODE Pnda
    PLUGIN_CODE P086
    FORMATS ${FORMATS}
    VST3_CATEGORIES Fx "Pitch Shift" Dynamics
    MICROPHONE_PERMISSION_ENABLED TRUE)

juce_add_binary_data(Panda86Assets SOURCES Assets/Orbitron-Variable.ttf)
set_target_properties(Panda86Assets PROPERTIES POSITION_INDEPENDENT_CODE ON)

target_sources(Panda86 PRIVATE Source/PluginProcessor.cpp Source/ui/PluginEditor.cpp)

target_compile_definitions(Panda86 PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Panda86
    PRIVATE Panda86Assets juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags
           juce::juce_recommended_warning_flags)

option(PANDA86_TESTS "Compilar las pruebas de DSP" OFF)
if(PANDA86_TESTS)
    juce_add_console_app(Panda86Tests)
    target_sources(Panda86Tests PRIVATE Tests/DspTests.cpp)
    target_compile_definitions(Panda86Tests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(Panda86Tests PRIVATE juce::juce_audio_basics juce::juce_recommended_config_flags)
endif()
