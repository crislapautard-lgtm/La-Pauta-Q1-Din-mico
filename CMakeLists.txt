cmake_minimum_required(VERSION 3.22)
project(LaPautaQ1 VERSION 1.1.0 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 8.0.4 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(LaPautaQ1
    COMPANY_NAME "La Pauta"
    PLUGIN_MANUFACTURER_CODE Lpta
    PLUGIN_CODE Lpq1
    FORMATS VST3
    PRODUCT_NAME "La Pauta Q1 Dinamico"
    VST3_CATEGORIES Fx EQ
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_generate_juce_header(LaPautaQ1)
target_sources(LaPautaQ1 PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/Ui/Look.cpp
    Source/Ui/GraphView.cpp
    Source/Ui/BandPanel.cpp)
target_compile_definitions(LaPautaQ1 PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(LaPautaQ1 PRIVATE juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_lto_flags)

option(LAPAUTA_TESTS "Compilar las pruebas" ON)
if(LAPAUTA_TESTS)
    add_executable(LaPautaQ1Tests Tests/Tests.cpp)
    target_link_libraries(LaPautaQ1Tests PRIVATE LaPautaQ1)
    target_include_directories(LaPautaQ1Tests PRIVATE Source
        $<TARGET_PROPERTY:LaPautaQ1,INCLUDE_DIRECTORIES>)
    target_compile_definitions(LaPautaQ1Tests PRIVATE
        $<TARGET_PROPERTY:LaPautaQ1,COMPILE_DEFINITIONS>)
    enable_testing()
    add_test(NAME LaPautaQ1Tests COMMAND LaPautaQ1Tests)
endif()
