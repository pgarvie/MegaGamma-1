cmake_minimum_required(VERSION 3.22)
project(MegaGamma1 VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
if(MSVC)
  set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(MG1_BUILD_TESTS "Build the DSP unit tests (no JUCE needed)" ON)
option(MG1_TESTS_ONLY  "Only build the DSP tests, do not fetch JUCE" OFF)
option(MG1_BUILD_TOOLS "Build the offscreen UI screenshot tool" OFF)

if(MG1_BUILD_TESTS)
  enable_testing()
  add_executable(mg1_dsp_tests Tests/dsp_tests.cpp)
  target_include_directories(mg1_dsp_tests PRIVATE Source/DSP)
  if(NOT MSVC)
    target_compile_options(mg1_dsp_tests PRIVATE -O2 -Wall -Wextra)
  endif()
  add_test(NAME dsp_tests COMMAND mg1_dsp_tests)
endif()

if(MG1_TESTS_ONLY)
  return()
endif()

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.12 GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(MegaGamma1
  COMPANY_NAME "PLEXIS Labs"
    BUNDLE_ID com.plexislabs.megagamma1
  PLUGIN_MANUFACTURER_CODE Plxs
  PLUGIN_CODE MgG1
  PRODUCT_NAME "MegaGamma-1"
  FORMATS VST3 Standalone
  IS_SYNTH TRUE
  NEEDS_MIDI_INPUT TRUE
  VST3_CATEGORIES Instrument Synth
  COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(MegaGamma1 PRIVATE Source/PluginProcessor.cpp Source/PluginEditor.cpp)
target_include_directories(MegaGamma1 PRIVATE Source)
target_compile_definitions(MegaGamma1 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0)
target_link_libraries(MegaGamma1 PRIVATE juce::juce_audio_utils juce::juce_audio_processors
  PUBLIC juce::juce_recommended_config_flags)

if(MG1_BUILD_TOOLS)
  juce_add_console_app(mg1_screenshot PRODUCT_NAME "mg1_screenshot")
  target_sources(mg1_screenshot PRIVATE Tools/screenshot.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_include_directories(mg1_screenshot PRIVATE Source)
  target_compile_definitions(mg1_screenshot PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(mg1_screenshot PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
  juce_add_console_app(mg1_smoke PRODUCT_NAME "mg1_smoke")
  target_sources(mg1_smoke PRIVATE Tools/plugin_smoke.cpp Source/PluginProcessor.cpp Source/PluginEditor.cpp)
  target_include_directories(mg1_smoke PRIVATE Source)
  target_compile_definitions(mg1_smoke PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_MODAL_LOOPS_PERMITTED=1)
  target_link_libraries(mg1_smoke PRIVATE juce::juce_audio_utils juce::juce_audio_processors juce::juce_recommended_config_flags)
endif()
