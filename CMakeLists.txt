cmake_minimum_required(VERSION 3.22)
project(BUETTEN VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(APPLE)
    set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "" FORCE)
    if(NOT CMAKE_OSX_ARCHITECTURES)
        set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)
    endif()
endif()

if(MSVC)
    # static runtime: no Visual C++ redistributable needed on the user's machine
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(BUETTEN_BUILD_TESTS "Build the offline test tools" OFF)
set(BUETTEN_JUCE_PATH "" CACHE PATH "Path to a local JUCE checkout (otherwise JUCE 8.0.15 is fetched)")

if(BUETTEN_JUCE_PATH)
    add_subdirectory(${BUETTEN_JUCE_PATH} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.15
        GIT_SHALLOW ON)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_plugin(Buetten
    COMPANY_NAME "trockenmoos"
    COMPANY_WEBSITE "https://www.trockenmoos.com"
    BUNDLE_ID "com.trockenmoos.buetten"
    PLUGIN_MANUFACTURER_CODE Trkm
    PLUGIN_CODE Bttn
    FORMATS VST3 AU Standalone
    PRODUCT_NAME "BUETTEN"
    DESCRIPTION "Spectral image synth - reads ink drawings like a score"
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD FALSE)

# ---------------------------------------------------------------------------
# Optional scans of Christoph's ink drawings.
#   assets/sheets/*.png|jpg  -> appear as extra built-in sheets ("Blätter")
#   assets/ui/paper.jpg      -> replaces the generated paper background
# Without any scans everything is generated in code.
file(GLOB BUETTEN_SHEETS CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/sheets/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/sheets/*.jpg"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/sheets/*.jpeg")
file(GLOB BUETTEN_UI CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/*.png"
    "${CMAKE_CURRENT_SOURCE_DIR}/assets/ui/*.jpg")
juce_add_binary_data(BuettenAssets
    NAMESPACE BuettenAssets
    SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/assets/README.md" ${BUETTEN_SHEETS} ${BUETTEN_UI})

target_sources(Buetten PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Params.cpp
    Source/Sheets.cpp
    Source/Presets.cpp)

target_include_directories(Buetten PRIVATE Source)

target_compile_definitions(Buetten PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(Buetten
    PRIVATE
        BuettenAssets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

if(BUETTEN_BUILD_TESTS)
    # links the plug-in code directly: audio torture tests + GUI snapshots
    juce_add_console_app(BuettenTests PRODUCT_NAME "BuettenTests")
    target_sources(BuettenTests PRIVATE tests/Tests.cpp)
    target_include_directories(BuettenTests PRIVATE $<TARGET_PROPERTY:Buetten,INCLUDE_DIRECTORIES>)
    target_compile_definitions(BuettenTests PRIVATE $<TARGET_PROPERTY:Buetten,COMPILE_DEFINITIONS>)
    target_link_libraries(BuettenTests PRIVATE Buetten)

    # loads the built VST3 like a DAW would
    juce_add_console_app(BuettenHostCheck PRODUCT_NAME "BuettenHostCheck")
    target_sources(BuettenHostCheck PRIVATE tests/HostCheck.cpp)
    target_compile_definitions(BuettenHostCheck PRIVATE
        JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(BuettenHostCheck PRIVATE
        juce::juce_audio_processors juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
