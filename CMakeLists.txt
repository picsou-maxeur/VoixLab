cmake_minimum_required(VERSION 3.22)

# Le numéro de version est écrit ici, et nulle part ailleurs.
project(VoixLab VERSION 2.8.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE est téléchargé automatiquement au premier configure, puis corrigé :
#   cmake/PatchJuceWasapi.cmake  : micro WASAPI en entrée seule
#   cmake/PatchJuceDisplay.cmake : affichage qui restait figé sans signal de rafraîchissement
include(FetchContent)
FetchContent_Declare(JUCE
    URL https://github.com/juce-framework/JUCE/archive/refs/tags/7.0.12.zip
    PATCH_COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchJuceWasapi.cmake
          COMMAND ${CMAKE_COMMAND} -DJUCE_DIR=<SOURCE_DIR> -P ${CMAKE_CURRENT_SOURCE_DIR}/cmake/PatchJuceDisplay.cmake)
FetchContent_MakeAvailable(JUCE)

juce_add_gui_app(VoixLab
    PRODUCT_NAME "VoixLab"
    COMPANY_NAME "VoixLab"
    VERSION ${PROJECT_VERSION}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Resources/icon.png")

file(GLOB_RECURSE VOIXLAB_SOURCES CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/*.h")
target_sources(VoixLab PRIVATE ${VOIXLAB_SOURCES})

# Réduction de bruit : les poids du réseau DPDFNet-2 (Ceva, licence Apache 2.0) sont rangés dans l'exe.
juce_add_binary_data(VoixLabData SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/ThirdParty/dpdfnet/dpdfnet2_48k.bin"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ruban_effet.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/Resources/ruban_assistant.png")
if(MINGW)
    # MinGW n'aligne pas la pile comme AVX le demande : on interdit les accès « alignés » dans ces calculs.
    set_source_files_properties("${CMAKE_CURRENT_SOURCE_DIR}/Source/audio/NoiseNet.cpp"
        PROPERTIES COMPILE_OPTIONS "-fno-lto;-Wa,-muse-unaligned-vector-move")
endif()

# Réglages communs à l'appli et aux essais.
function(voixlab_setup target)
    target_compile_definitions(${target} PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_USE_MP3AUDIOFORMAT=1
        JUCE_DISPLAY_SPLASH_SCREEN=0
        JUCE_REPORT_APP_USAGE=0
        JUCE_WASAPI=1
        JUCE_DIRECTSOUND=1
        JUCE_APPLICATION_NAME_STRING="VoixLab"
        JUCE_APPLICATION_VERSION_STRING="${PROJECT_VERSION}")

    if(WIN32)
        # Identifiants de Media Foundation (décodage des m4a, mp4… : la bibliothèque elle-même est chargée à la demande)
        target_link_libraries(${target} PRIVATE mfuuid ole32 shell32 uuid)
    endif()

    if(MSVC)
        # Les textes du code sont en UTF-8 (accents).
        target_compile_options(${target} PRIVATE /utf-8)
    endif()

    target_link_libraries(${target}
        PRIVATE
            juce::juce_gui_basics
            juce::juce_gui_extra
            juce::juce_audio_basics
            juce::juce_audio_devices
            juce::juce_audio_formats
            VoixLabData
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_lto_flags
            juce::juce_recommended_warning_flags)
endfunction()

voixlab_setup(VoixLab)

# Essais automatiques (dossier tests/) : ajoute -DVOIXLAB_TESTS=ON, puis lance VoixLabTests.
option(VOIXLAB_TESTS "Compiler aussi les essais automatiques" OFF)
if(VOIXLAB_TESTS)
    juce_add_console_app(VoixLabTests PRODUCT_NAME "VoixLabTests" VERSION ${PROJECT_VERSION})
    file(GLOB VOIXLAB_TEST_SOURCES CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.cpp"
        "${CMAKE_CURRENT_SOURCE_DIR}/tests/*.h")
    # Tout le code sauf la fenêtre et les pages.
    set(VOIXLAB_CORE_SOURCES ${VOIXLAB_SOURCES})
    list(FILTER VOIXLAB_CORE_SOURCES EXCLUDE REGEX "/Source/(Main|MainComponent)\\.(cpp|h)$|/Source/ui/")
    target_sources(VoixLabTests PRIVATE ${VOIXLAB_TEST_SOURCES} ${VOIXLAB_CORE_SOURCES})
    target_include_directories(VoixLabTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Source")
    voixlab_setup(VoixLabTests)
endif()
