cmake_minimum_required(VERSION 3.22)
project(TapeMaster VERSION 1.2.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

set(TAPEMASTER_JUCE_DIR "" CACHE PATH "Use an existing JUCE checkout")
if(TAPEMASTER_JUCE_DIR)
    add_subdirectory("${TAPEMASTER_JUCE_DIR}" "${CMAKE_BINARY_DIR}/JUCE")
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 8.0.12
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_binary_data(TapeMasterArtwork SOURCES assets/tape-bay.jpg)
set_target_properties(TapeMasterArtwork PROPERTIES POSITION_INDEPENDENT_CODE ON)

juce_add_plugin(TapeMaster
    COMPANY_NAME "TapeMaster Audio"
    BUNDLE_ID audio.tapemaster.plugin
    PLUGIN_MANUFACTURER_CODE Tpam
    PLUGIN_CODE Tpm1
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx
    PRODUCT_NAME "TapeMaster")

target_sources(TapeMaster PRIVATE
    Source/TapeEngine.cpp
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp)

target_compile_definitions(TapeMaster PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(TapeMaster PRIVATE
    TapeMasterArtwork
    juce::juce_audio_utils
    PUBLIC
    juce::juce_recommended_config_flags
    juce::juce_recommended_warning_flags)
