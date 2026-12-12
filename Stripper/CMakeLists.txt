cmake_minimum_required(VERSION 3.22)
project(Stripper VERSION 0.5.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")

include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                          GIT_TAG 8.0.18-security GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)

juce_add_plugin(Stripper
    PRODUCT_NAME "Stripper"
    COMPANY_NAME "Alex"
    PLUGIN_MANUFACTURER_CODE Alxm
    PLUGIN_CODE Strp
    FORMATS AU VST3
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD TRUE)

target_sources(Stripper PRIVATE Source/PluginProcessor.cpp)
target_compile_definitions(Stripper PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Stripper PRIVATE juce::juce_audio_utils juce::juce_dsp
                      PUBLIC juce::juce_recommended_config_flags)
