cmake_minimum_required(VERSION 3.22)

project(FRACTURE VERSION 0.7.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

if (MSVC)
    add_compile_options(/utf-8)
endif()

# ---------------------------------------------------------------------------
# JUCE
#   Preferred: configure with -DJUCE_DIR="C:/path/to/JUCE"
#   Fallback : CMake downloads the pinned JUCE tag with FetchContent.
# ---------------------------------------------------------------------------
set(FRACTURE_JUCE_TAG "8.0.6" CACHE STRING "JUCE git tag used by FetchContent")

if (DEFINED JUCE_DIR AND EXISTS "${JUCE_DIR}/CMakeLists.txt")
    message(STATUS "FRACTURE: using local JUCE at ${JUCE_DIR}")
    add_subdirectory("${JUCE_DIR}" JUCE)
elseif (EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/JUCE/CMakeLists.txt")
    message(STATUS "FRACTURE: using bundled JUCE checkout")
    add_subdirectory(JUCE)
else()
    include(FetchContent)
    message(STATUS "FRACTURE: fetching JUCE ${FRACTURE_JUCE_TAG} (set -DJUCE_DIR to use a local copy)")
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        ${FRACTURE_JUCE_TAG}
        GIT_SHALLOW    TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

# Keep the build tree self-contained; packaging and explicit install targets
# decide where the VST3 lands.
option(FRACTURE_COPY_PLUGIN_AFTER_BUILD "Copy the VST3 bundle into the system VST3 folder after building" OFF)

juce_add_plugin(FRACTURE
    VERSION 0.7.0
    COMPANY_NAME "ACNA Audio"
    BUNDLE_ID "audio.acna.fracture"
    PLUGIN_MANUFACTURER_CODE Acna
    PLUGIN_CODE AcFr
    PRODUCT_NAME "ACNA FRACTURE"
    PLUGIN_CATEGORY "Instrument"
    VST3_CATEGORIES "Instrument"
    DESCRIPTION "Generative drum synthesis, polymetric sequencing, and punchy percussion."
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD ${FRACTURE_COPY_PLUGIN_AFTER_BUILD}
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    ICON_SMALL "${CMAKE_CURRENT_SOURCE_DIR}/Assets/acna-icon.png"
    )

juce_generate_juce_header(FRACTURE)

target_sources(FRACTURE PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Parameters.cpp
    Source/Parameters.h
    Source/dsp/DrumVoice.cpp
    Source/dsp/DrumVoice.h
    Source/dsp/Helpers.h
    Source/dsp/PatternModel.cpp
    Source/dsp/PatternModel.h
    Source/ui/EnvelopeEditor.cpp
    Source/ui/EnvelopeEditor.h
    Source/ui/LookAndFeel.cpp
    Source/ui/LookAndFeel.h
    Source/ui/Theme.h)

target_include_directories(FRACTURE PRIVATE Source)

target_compile_definitions(FRACTURE PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_MODAL_LOOPS_PERMITTED=0
    JUCE_STRICT_REFCOUNTEDPOINTER=1)

target_link_libraries(FRACTURE
    PRIVATE
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------------------
# Headless smoke test
#   cmake --build build --config Release --target FRACTURE_SmokeTest
#   build/FRACTURE_SmokeTest_artefacts/Release/FRACTURE_SmokeTest.exe
# ---------------------------------------------------------------------------
option(FRACTURE_BUILD_TESTS "Build the FRACTURE headless smoke test" ON)

if (FRACTURE_BUILD_TESTS)
    juce_add_console_app(FRACTURE_SmokeTest PRODUCT_NAME "FRACTURE Smoke Test")

    target_sources(FRACTURE_SmokeTest PRIVATE Tests/SmokeTest.cpp)

    target_include_directories(FRACTURE_SmokeTest PRIVATE
        Source
        "${CMAKE_CURRENT_BINARY_DIR}/FRACTURE_artefacts/JuceLibraryCode")

    target_compile_definitions(FRACTURE_SmokeTest PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0)

    target_link_libraries(FRACTURE_SmokeTest
        PRIVATE
            FRACTURE
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_audio_formats
            juce::juce_dsp
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)

    juce_add_console_app(FRACTURE_EDITOR_PREVIEW PRODUCT_NAME "FRACTURE Editor Preview")

    target_sources(FRACTURE_EDITOR_PREVIEW PRIVATE Tests/EditorPreview.cpp)

    target_include_directories(FRACTURE_EDITOR_PREVIEW PRIVATE
        Source
        "${CMAKE_CURRENT_BINARY_DIR}/FRACTURE_artefacts/JuceLibraryCode")

    target_compile_definitions(FRACTURE_EDITOR_PREVIEW PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_MODAL_LOOPS_PERMITTED=0)

    target_link_libraries(FRACTURE_EDITOR_PREVIEW
        PRIVATE
            FRACTURE
            juce::juce_audio_utils
            juce::juce_audio_processors
            juce::juce_gui_extra
        PUBLIC
            juce::juce_recommended_config_flags
            juce::juce_recommended_warning_flags)
endif()

# ---------------------------------------------------------------------------
# Explicit system VST3 install (Windows: C:\Program Files\Common Files\VST3)
#   cmake --build build --config Release --target install_vst3
# ---------------------------------------------------------------------------
if (APPLE)
    set(FRACTURE_SYSTEM_VST3_DIR "$ENV{HOME}/Library/Audio/Plug-Ins/VST3")
elseif (WIN32)
    if (CMAKE_SIZEOF_VOID_P EQUAL 8)
        set(FRACTURE_SYSTEM_VST3_DIR "$ENV{CommonProgramW6432}/VST3")
    else()
        set(FRACTURE_SYSTEM_VST3_DIR "$ENV{CommonProgramFiles\(x86\)}/VST3")
    endif()
else()
    set(FRACTURE_SYSTEM_VST3_DIR "$ENV{HOME}/.vst3")
endif()

if (TARGET FRACTURE_VST3)
    add_custom_target(install_vst3
        COMMAND ${CMAKE_COMMAND} -E make_directory "${FRACTURE_SYSTEM_VST3_DIR}"
        COMMAND ${CMAKE_COMMAND} -E copy_directory
                "$<TARGET_GENEX_EVAL:FRACTURE_VST3,$<TARGET_PROPERTY:FRACTURE_VST3,JUCE_PLUGIN_ARTEFACT_FILE>>"
                "${FRACTURE_SYSTEM_VST3_DIR}/ACNA FRACTURE.vst3"
        DEPENDS FRACTURE_VST3
        COMMENT "Installing ACNA FRACTURE.vst3 to ${FRACTURE_SYSTEM_VST3_DIR}"
        VERBATIM)
endif()
