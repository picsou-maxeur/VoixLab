cmake_minimum_required(VERSION 3.22)

project(VoixLab VERSION 1.12.2 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE est téléchargé automatiquement au premier configure, puis corrigé
# (cmake/PatchJuceWasapi.cmake : micro WASAPI en entrée seule, voir le fichier).
include(FetchContent)
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/7.0.12.zip
    PATCH_COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchJuceWasapi.cmake)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(VoixLab
    PRODUCT_NAME "VoixLab"
    COMPANY_NAME "VoixLab"
    VERSION 1.12.2
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png")

file(GLOB_RECURSE VOIXLAB_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(VoixLab PRIVATE ${VOIXLAB_SOURCES})

target_compile_definitions(VoixLab PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VoixLab,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VoixLab,JUCE_VERSION>")

if(MSVC)
    # Les textes du code sont en UTF-8 (accents).
    target_compile_options(VoixLab PRIVATE /utf-8)
endif()

target_link_libraries(VoixLab
    PRIVATE
        juce::juce_gui_basics
        juce::juce_audio_basics
        juce::juce_audio_devices
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)
