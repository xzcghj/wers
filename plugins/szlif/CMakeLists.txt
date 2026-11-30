# WERS Szlif: a mastering chain in one plugin. A standalone project that shares JUCE, doctest and libs/ui.
cmake_minimum_required(VERSION 3.22)
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
cmake_policy(SET CMP0091 NEW)
project(WersSzlif VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
# A static runtime means the plugin needs no Visual C++ redistributable on the machine.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

option(SZL_BUILD_TESTS "Build tests and tools" ON)

include(FetchContent)
set(FETCHCONTENT_QUIET ON)

if(MSVC)
    set(SZL_WARNINGS /W4 /permissive- /utf-8)
else()
    set(SZL_WARNINGS -Wall -Wextra -Wno-unused-parameter)
endif()

# Pass -DFETCHCONTENT_SOURCE_DIR_JUCE=<folder> and -DFETCHCONTENT_SOURCE_DIR_DOCTEST=<folder> to use local copies.
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG 8.0.17-security GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

if(SZL_BUILD_TESTS)
    enable_testing()
    FetchContent_Declare(doctest GIT_REPOSITORY https://github.com/doctest/doctest GIT_TAG v2.5.3 GIT_SHALLOW TRUE)
    set(DOCTEST_NO_INSTALL ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(doctest)
endif()

# The repository root, where libs/ui and libs/test live.
set(SZL_REPO ${CMAKE_CURRENT_SOURCE_DIR}/../..)
# Test audio and helpers from libs/test, the plugin's own from tests/.
set(SZL_TEST_DIRS ${SZL_REPO}/libs/test ${CMAKE_CURRENT_SOURCE_DIR}/tests)

# --- DSP: plain C++, header only, testable without JUCE -------------------------------------------
add_library(szl_dsp INTERFACE)
target_include_directories(szl_dsp INTERFACE ${CMAKE_CURRENT_SOURCE_DIR}/src/dsp)

if(SZL_BUILD_TESTS)
    add_executable(szl_dsp_tests tests/dsp_tests.cpp)
    target_include_directories(szl_dsp_tests PRIVATE ${doctest_SOURCE_DIR}/doctest ${SZL_TEST_DIRS})
    target_link_libraries(szl_dsp_tests PRIVATE szl_dsp)
    target_compile_options(szl_dsp_tests PRIVATE ${SZL_WARNINGS})
    if(MSVC)
        target_compile_options(szl_dsp_tests PRIVATE /O2)
    endif()
    add_test(NAME szl_dsp_tests COMMAND szl_dsp_tests)
endif()

# --- Plugin ---------------------------------------------------------------------------------------
add_subdirectory(${SZL_REPO}/libs/ui ${CMAKE_CURRENT_BINARY_DIR}/wers_ui)

juce_add_plugin(WersSzlif
    COMPANY_NAME "WERS"
    COMPANY_WEBSITE ""
    BUNDLE_ID "app.wers.szlif"
    PLUGIN_MANUFACTURER_CODE Wers
    PLUGIN_CODE Wszl
    FORMATS VST3
    PRODUCT_NAME "WERS Szlif"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES Fx Mastering
    VERSION ${PROJECT_VERSION})

target_sources(WersSzlif PRIVATE
    src/plugin/Params.cpp
    src/plugin/FactoryPresets.cpp
    src/plugin/SzlifProcessor.cpp
    src/ui/SzlLook.cpp
    src/ui/Knob.cpp
    src/ui/Meters.cpp
    src/ui/SpectrumView.cpp
    src/ui/SzlifEditor.cpp)
target_include_directories(WersSzlif PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_compile_definitions(WersSzlif PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    DONT_SET_USING_JUCE_NAMESPACE=1)
if(MSVC)
    target_compile_options(WersSzlif PRIVATE /utf-8)
endif()
target_link_libraries(WersSzlif
    PRIVATE
        szl_dsp
        wers_ui
        WersFonts
        juce::juce_audio_processors
        juce::juce_audio_formats
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)

# Programs that use the plugin's JUCE modules without compiling them a second time.
function(szl_add_plugin_program name source)
    add_executable(${name} ${source})
    target_include_directories(${name} PRIVATE
        ${doctest_SOURCE_DIR}/doctest
        ${SZL_TEST_DIRS}
        ${JUCE_MODULES_DIR}
        "$<TARGET_PROPERTY:WersSzlif,INCLUDE_DIRECTORIES>")
    target_compile_definitions(${name} PRIVATE "$<TARGET_PROPERTY:WersSzlif,COMPILE_DEFINITIONS>")
    target_link_libraries(${name} PRIVATE WersSzlif)
    if(MSVC)
        target_compile_options(${name} PRIVATE /utf-8)
    endif()
endfunction()

if(SZL_BUILD_TESTS)
    szl_add_plugin_program(szl_plugin_tests tests/plugin_tests.cpp)
    add_test(NAME szl_plugin_tests COMMAND szl_plugin_tests)
    szl_add_plugin_program(szl_ui_shots tests/ui_shots.cpp)
    szl_add_plugin_program(szl_render tools/szl_render.cpp)
endif()
