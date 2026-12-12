cmake_minimum_required(VERSION 3.22)
project(TapeDAW VERSION 1.5.0 LANGUAGES C CXX)

include(CTest)
option(TAPEDAW_ENABLE_ASIO "Enable JUCE ASIO support on Windows" OFF)
option(TAPEDAW_BUILD_APP "Build the standalone JUCE application" ON)
find_package(Threads REQUIRED)
add_library(TapeState Source/TapeState.cpp Source/TrackStorage.cpp Source/TapeStream.cpp Source/ChannelProcessor.cpp Source/TapeEmulation.cpp Source/HallReverb.cpp Source/BbdDelay.cpp Source/EffectsBus.cpp Source/Chorus.cpp)
target_link_libraries(TapeState PUBLIC Threads::Threads)
target_compile_features(TapeState PUBLIC cxx_std_17)
target_include_directories(TapeState PUBLIC Source)
if(BUILD_TESTING)
    add_executable(TapeStateTests Tests/TapeStateTests.cpp)
    target_link_libraries(TapeStateTests PRIVATE TapeState)
    foreach(suite mixer transport boundaries counter double-stop bounce-routing)
        add_test(NAME ${suite} COMMAND TapeStateTests ${suite})
    endforeach()
    add_executable(TapeAudioTests Tests/TapeAudioTests.cpp)
    target_link_libraries(TapeAudioTests PRIVATE TapeState)
    # An upgraded CTest manifest must never invoke executables from older releases.
    set_target_properties(TapeStateTests PROPERTIES OUTPUT_NAME "TapeStateTests-${PROJECT_VERSION}")
    set_target_properties(TapeAudioTests PROPERTIES OUTPUT_NAME "TapeAudioTests-${PROJECT_VERSION}")
    foreach(suite overwrite failed-publish duplex sample-rates buffer-wrap end-of-tape standby monitoring routed-inputs stereo-bounce channel-dsp channel-routing tape-playback-dsp tape-generations hall-reverb bbd-delay stereo-chorus assignable-fx cassette-snapshot varispeed speed-sweep)
        add_test(NAME ${suite} COMMAND TapeAudioTests ${suite})
    endforeach()
endif()

if(TAPEDAW_BUILD_APP)
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 29396c22c93392d6738e021b83196283d6e4d850)
    FetchContent_MakeAvailable(JUCE)
    juce_add_binary_data(TapeArtwork SOURCES
        Assets/MainPanel.png Assets/FaderCap.png
        Assets/ChannelKnob.png Assets/SpeedKnob.png Assets/source_switch_cap.png
        Assets/button_arm_off.png Assets/button_arm_on.png
        Assets/FX/FX_Background.png
        Assets/FX/fx_knob_small.png Assets/FX/fx_knob_medium.png Assets/FX/fx_knob_large.png
        Assets/FX/fx_bypass_off.png Assets/FX/fx_bypass_on.png
        Assets/FX/delay_power_off.png Assets/FX/delay_power_on.png)
    juce_add_gui_app(TapeDAW PRODUCT_NAME "TapeDAW" COMPANY_NAME "TapeDAW")
    target_sources(TapeDAW PRIVATE Source/Main.cpp Source/MainPanel.cpp Source/AudioController.cpp Source/FxPanel.cpp Source/MidiControl.cpp Source/CassetteProject.cpp Source/CassetteFace.cpp)
    target_compile_definitions(TapeDAW PRIVATE TAPEDAW_VERSION_STRING="${PROJECT_VERSION}" JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_WIN_WEBVIEW2=0)
    if(TAPEDAW_ENABLE_ASIO AND WIN32)
        target_compile_definitions(TapeDAW PRIVATE JUCE_ASIO=1)
    endif()
    target_link_libraries(TapeDAW PRIVATE TapeState TapeArtwork juce::juce_audio_utils
        juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
