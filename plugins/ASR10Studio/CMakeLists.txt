# ASR-10 STUDIO: builds on its own (cmake -S . -B <dir>) or as part of audio-plugin-coder.
cmake_minimum_required(VERSION 3.22)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    project(ASR10Studio VERSION 1.0.0 LANGUAGES C CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(ASR10_JUCE "${CMAKE_CURRENT_SOURCE_DIR}/../../_tools/JUCE" CACHE PATH "JUCE 9 checkout")
    add_subdirectory("${ASR10_JUCE}" "${CMAKE_BINARY_DIR}/JUCE" EXCLUDE_FROM_ALL)
    if(MSVC)
        add_compile_options(/MP2)
    endif()
endif()

juce_add_binary_data(Asr10Assets HEADER_NAME "Asr10Assets.h" NAMESPACE Asr10Assets SOURCES
    Assets/fonts/ChakraPetch-Bold.ttf Assets/fonts/ChakraPetch-SemiBold.ttf Assets/fonts/VT323-Regular.ttf
    Assets/ui/face.jpg Assets/ui/page.jpg Assets/ui/hit.png Assets/ui/owner.png Assets/ui/keys1.jpg Assets/ui/keys2.jpg Assets/ui/keys3.jpg)

juce_add_plugin(ASR10Studio
    COMPANY_NAME "NutsoSix"  PLUGIN_MANUFACTURER_CODE Noiz  PLUGIN_CODE AsrS
    PRODUCT_NAME "ASR-10 STUDIO"  VERSION 1.0.0  FORMATS VST3 Standalone
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Assets/icon.png"
    IS_SYNTH TRUE  NEEDS_MIDI_INPUT TRUE  NEEDS_MIDI_OUTPUT FALSE  IS_MIDI_EFFECT FALSE  EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    MICROPHONE_PERMISSION_ENABLED TRUE  VST3_CATEGORIES Instrument Sampler  COPY_PLUGIN_AFTER_BUILD FALSE)

set(ASR10_SOURCES Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Desk.cpp Source/Home.cpp Source/Engine.cpp Source/Factory.cpp Source/Library.cpp Source/SampleEdit.cpp Source/disk/DiskImage.cpp)
set(ASR10_LIBS Asr10Assets juce::juce_audio_utils juce::juce_audio_formats juce::juce_dsp juce::juce_gui_extra juce::juce_recommended_config_flags)
set(ASR10_DEFS JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0 JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1 _USE_MATH_DEFINES=1 NOMINMAX=1)
target_sources(ASR10Studio PRIVATE ${ASR10_SOURCES})
target_include_directories(ASR10Studio PRIVATE Source)
target_compile_definitions(ASR10Studio PUBLIC ${ASR10_DEFS} JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1 $<$<PLATFORM_ID:Windows>:JUCE_ASIO=1>)
target_link_libraries(ASR10Studio PRIVATE ${ASR10_LIBS} PUBLIC juce::juce_recommended_lto_flags)
target_sources(ASR10Studio_Standalone PRIVATE Source/standalone/Asr10StandaloneApp.cpp)
if(MSVC)
    set_source_files_properties(Source/Engine.cpp Source/Factory.cpp PROPERTIES COMPILE_OPTIONS "/fp:fast")
endif()

option(ASR10_TESTS "Build the tests" OFF)
if(ASR10_TESTS)
    juce_add_console_app(AsrPluginTests PRODUCT_NAME "AsrPluginTests")
    target_sources(AsrPluginTests PRIVATE Tests/PluginTests.cpp ${ASR10_SOURCES})
    target_include_directories(AsrPluginTests PRIVATE Source)
    target_compile_definitions(AsrPluginTests PRIVATE ${ASR10_DEFS} JucePlugin_Name="ASR-10 STUDIO" JucePlugin_VersionString="1.0.0" JucePlugin_IsSynth=1 JucePlugin_WantsMidiInput=1 JucePlugin_ProducesMidiOutput=0 JucePlugin_IsMidiEffect=0)
    target_link_libraries(AsrPluginTests PRIVATE ${ASR10_LIBS})
endif()
