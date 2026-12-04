cmake_minimum_required(VERSION 3.22)
project(Submerge VERSION 1.0.0 LANGUAGES C CXX)

include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.12
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

set(formats VST3)
if(APPLE)
    list(APPEND formats AU)
endif()
juce_add_plugin(Submerge
    COMPANY_NAME "D.A PRODUCTION"
    BUNDLE_ID com.daproduction.submerge
    PLUGIN_MANUFACTURER_CODE DaPr
    PLUGIN_CODE Sbmg
    PRODUCT_NAME "SUBMERGE"
    FORMATS ${formats}
    VST3_CATEGORIES Fx Filter
    AU_MAIN_TYPE kAudioUnitType_Effect
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(TidelineArt SOURCES
    Assets/panel.png Assets/knob.png Assets/socket.png
    Assets/track.png Assets/thumb.png Assets/button.png)
set_target_properties(TidelineArt PROPERTIES POSITION_INDEPENDENT_CODE ON)
target_sources(Submerge PRIVATE Source/Submerge.cpp)
target_compile_features(Submerge PRIVATE cxx_std_17)
target_compile_definitions(Submerge PRIVATE
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(Submerge PRIVATE TidelineArt juce::juce_audio_utils
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
