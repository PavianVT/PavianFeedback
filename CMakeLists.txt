cmake_minimum_required(VERSION 3.22)
project(PavianFeedback VERSION 0.2.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Windows: Laufzeitbibliothek fest einbinden -> die .exe laeuft ohne extra Visual-C++-Installation
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.4
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# Logo als BinaryData einbetten
juce_add_binary_data(PavianAssets SOURCES Assets/logo.svg)

# ------------------------------------------------------------------ Standalone-App
juce_add_gui_app(PavianFeedbackApp
    PRODUCT_NAME "PavianFeedback"
    COMPANY_NAME "MeineFirma"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "PavianFeedback braucht Zugriff auf die Audio-Eingaenge, um Feedback zu erkennen.")

target_sources(PavianFeedbackApp PRIVATE
    Source/Main.cpp
    Source/MainComponent.cpp Source/MainComponent.h
    Source/Ui.h Source/AppAudio.h Source/Engine.h Source/Dsp.h Source/Detector.h)

target_compile_definitions(PavianFeedbackApp PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:PavianFeedbackApp,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:PavianFeedbackApp,JUCE_VERSION>"
    JUCE_WASAPI=1
    JUCE_WASAPI_EXCLUSIVE=1
    JUCE_DIRECTSOUND=1)

# Optional: ASIO (empfohlen fuer <= 2 ms). Steinberg ASIO SDK separat herunterladen:
#   cmake -B build -DASIO_SDK_DIR="C:/SDKs/asiosdk"
set(ASIO_SDK_DIR "" CACHE PATH "Pfad zum Steinberg ASIO SDK (optional)")
if(ASIO_SDK_DIR)
    target_compile_definitions(PavianFeedbackApp PRIVATE JUCE_ASIO=1)
    target_include_directories(PavianFeedbackApp PRIVATE
        "${ASIO_SDK_DIR}/common" "${ASIO_SDK_DIR}/host" "${ASIO_SDK_DIR}/host/pc")
endif()

target_link_libraries(PavianFeedbackApp
    PRIVATE
        PavianAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

# ------------------------------------------------------------------ VST3-Plugin
# Auf CI-Servern (GitHub Actions) nicht in den System-Ordner kopieren
if(DEFINED ENV{CI})
    set(PF_COPY FALSE)
else()
    set(PF_COPY TRUE)
endif()

juce_add_plugin(PavianFeedbackPlugin
    COMPANY_NAME "MeineFirma"
    PLUGIN_MANUFACTURER_CODE Mfrm
    PLUGIN_CODE Pvfb
    FORMATS VST3
    PRODUCT_NAME "PavianFeedback"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    VST3_CATEGORIES Fx
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD ${PF_COPY})

target_sources(PavianFeedbackPlugin PRIVATE
    Source/PluginProcessor.cpp Source/PluginProcessor.h
    Source/Engine.h Source/Dsp.h Source/Detector.h)

target_compile_definitions(PavianFeedbackPlugin PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(PavianFeedbackPlugin
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)
