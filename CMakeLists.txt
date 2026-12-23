cmake_minimum_required(VERSION 3.22)

# Universal binary (Intel + Apple Silicon). Must be set before project().
set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Oldest supported macOS")
set(CMAKE_OSX_ARCHITECTURES "x86_64;arm64" CACHE STRING "macOS architectures")
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

project(MemoryJuno VERSION 1.0.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(MJ_PLUGIN "Build the plug-in (needs JUCE)" ON)
option(MJ_TESTS "Build the DSP tests" ON)
option(MJ_INSTALL "Copy the plug-in to the user's plug-in folder after building" OFF)
option(MJ_PLUGIN_TESTS "Build the plug-in level checks" OFF)
set(JUCE_DIR_PATH "" CACHE PATH "Local JUCE folder; empty = download JUCE 8.0.8")

if(MJ_TESTS)
  enable_testing()
  add_executable(MemoryJunoTests Tests/tests.cpp)
  add_test(NAME dsp COMMAND MemoryJunoTests)
endif()

if(MJ_PLUGIN)
  if(JUCE_DIR_PATH)
    add_subdirectory("${JUCE_DIR_PATH}" JUCE)
  else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.8 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
  endif()

  set(MJ_FORMATS VST3 Standalone)
  if(APPLE)
    list(APPEND MJ_FORMATS AU)
  endif()

  juce_add_plugin(MemoryJuno
    PRODUCT_NAME "MEMORY JUNO"
    COMPANY_NAME "Memory Juno Project"
    BUNDLE_ID "com.memoryjunoproject.memoryjuno"
    PLUGIN_MANUFACTURER_CODE Mjpr
    PLUGIN_CODE Mjn1
    FORMATS ${MJ_FORMATS}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT FALSE
    VST3_CATEGORIES Instrument Synth
    AU_MAIN_TYPE kAudioUnitType_MusicDevice
    COPY_PLUGIN_AFTER_BUILD ${MJ_INSTALL})

  target_sources(MemoryJuno PRIVATE Source/plugin/PluginProcessor.cpp Source/plugin/PluginEditor.cpp)
  target_compile_definitions(MemoryJuno PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
  target_link_libraries(MemoryJuno
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

  if(MJ_PLUGIN_TESTS)
    target_compile_definitions(MemoryJuno PUBLIC JUCE_MODAL_LOOPS_PERMITTED=1)   # lets the check pump messages
    add_executable(MemoryJunoPluginCheck Tests/plugin_check.cpp)
    target_include_directories(MemoryJunoPluginCheck PRIVATE $<TARGET_PROPERTY:MemoryJuno,INCLUDE_DIRECTORIES>)
    target_compile_definitions(MemoryJunoPluginCheck PRIVATE $<TARGET_PROPERTY:MemoryJuno,COMPILE_DEFINITIONS>)
    target_link_libraries(MemoryJunoPluginCheck PRIVATE MemoryJuno)
    juce_add_console_app(MemoryJunoHostCheck PRODUCT_NAME "MemoryJunoHostCheck")
    target_sources(MemoryJunoHostCheck PRIVATE Tests/host_check.cpp)
    target_compile_definitions(MemoryJunoHostCheck PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(MemoryJunoHostCheck PRIVATE juce::juce_audio_processors)
  endif()
endif()
