cmake_minimum_required(VERSION 3.22)

# Before project(): with MSVC, project() itself would fill in Debug.
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

# The version of all three products; the installer reads it from RSR Hub.exe.
project(RawSoundStudioSound VERSION 0.1.0 LANGUAGES C CXX)

# Static MSVC runtime: the installer needs no VC++ redistributable.
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE framework
add_subdirectory(modules/juce)

# ==============================================================================
# RSR Hub (standalone app). RSR Strip and RSR Bus connect to it on localhost;
# it also talks to Studio One (Mackie Control) and to a USB MIDI controller.
# ==============================================================================

juce_add_gui_app(Our360Hub
    COMPANY_NAME "RSR"
    PRODUCT_NAME "RSR Hub"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/hub/Assets/rsr_hub_icon.png"
)

juce_generate_juce_header(Our360Hub)

target_sources(Our360Hub
    PRIVATE
        hub/Source/Main.cpp
        hub/Source/Hub.cpp
        hub/Source/MainComponent.cpp
        hub/Source/MackieControl.cpp
        hub/Source/HubWidgets.cpp
        hub/Source/TrackOrder.cpp
        hub/Source/AutoMatcher.cpp
        hub/Source/HardwareController.cpp
        shared/ChannelStripPanel.cpp
)

target_include_directories(Our360Hub
    PRIVATE
        shared
        hub/Source
        plugins/OwnStrip/Source        # OwnStripLookAndFeel.h (console look of the plug-ins)
)

target_compile_definitions(Our360Hub
    PRIVATE
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:Our360Hub,JUCE_PRODUCT_NAME>"
        JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:Our360Hub,JUCE_VERSION>"
)

target_link_libraries(Our360Hub
    PRIVATE
        OwnStripAssets                 # knob / button / LED / VU images
        juce::juce_gui_extra
        juce::juce_audio_devices

    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ==============================================================================
# RSR Strip: our own channel strip - the SSL Native Channelstrip v6
# models from dsp/ (EQ + filters, compressor, gate/expander). Parameter IDs:
# shared/SSLParameterMap.h, display text: SSLDisplayText.h.
# Build: plugins/OwnStrip/build_ownstrip.bat (target OwnStrip_VST3)
# ==============================================================================

# DawTrackContext.cpp (RSR Strip / Bus): Studio One's track info over VST3 needs the
# VST3 SDK and the PreSonus Plug-In Extensions that ship with JUCE - for that file only.
set(OUR360_JUCE_FORMAT_TYPES ${CMAKE_CURRENT_SOURCE_DIR}/modules/juce/modules/juce_audio_processors_headless/format_types)
set_source_files_properties(shared/DawTrackContext.cpp PROPERTIES
    INCLUDE_DIRECTORIES "${OUR360_JUCE_FORMAT_TYPES}/VST3_SDK;${OUR360_JUCE_FORMAT_TYPES}")

juce_add_plugin(OwnStrip
    COMPANY_NAME "RSR"
    BUNDLE_ID "com.our360.ownstrip"

    # Studio One finds the plug-in in saved projects by these two codes: never change them.
    PLUGIN_MANUFACTURER_CODE Our0
    PLUGIN_CODE OwSt

    PRODUCT_NAME "RSR Strip"

    FORMATS VST3
    VST2_AUTO_ID FALSE

    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE

    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(OwnStrip)

# GUI images -> BinaryData.h
juce_add_binary_data(OwnStripAssets
    SOURCES
        plugins/OwnStrip/Assets/button_amber_on.png
        plugins/OwnStrip/Assets/button_dark_off.png
        plugins/OwnStrip/Assets/button_green_on.png
        plugins/OwnStrip/Assets/button_grey_off.png
        plugins/OwnStrip/Assets/button_red_on.png
        plugins/OwnStrip/Assets/fader_cap.png
        plugins/OwnStrip/Assets/knob_black.png
        plugins/OwnStrip/Assets/knob_blue.png
        plugins/OwnStrip/Assets/knob_brown.png
        plugins/OwnStrip/Assets/knob_green.png
        plugins/OwnStrip/Assets/knob_red.png
        plugins/OwnStrip/Assets/knob_silver.png
        plugins/OwnStrip/Assets/led_green.png
        plugins/OwnStrip/Assets/led_off.png
        plugins/OwnStrip/Assets/led_red.png
        plugins/OwnStrip/Assets/led_yellow.png
        plugins/OwnStrip/Assets/square_amber_on.png
        plugins/OwnStrip/Assets/square_green_on.png
        plugins/OwnStrip/Assets/square_off.png
        plugins/OwnStrip/Assets/square_red_on.png
        plugins/OwnStrip/Assets/vu_lit.png
        plugins/OwnStrip/Assets/vu_unlit.png
)

target_sources(OwnStrip
    PRIVATE
        plugins/OwnStrip/Source/PluginProcessor.cpp
        plugins/OwnStrip/Source/PluginEditor.cpp
        shared/ChannelStripPanel.cpp
        shared/OwnHubLink.cpp
        shared/DawTrackContext.cpp
        dsp/OwnStripEq.cpp
        dsp/OwnStripDynamics.cpp
)

target_include_directories(OwnStrip
    PRIVATE
        plugins/OwnStrip/Source
        dsp
        shared
)

target_compile_definitions(OwnStrip
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OwnStrip
    PRIVATE
        OwnStripAssets
        juce::juce_audio_utils

    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

# ==============================================================================
# RSR Bus: our own bus compressor - the SSL Native Bus Compressor v6 model
# (dsp/OwnBusComp) + TUBE output stage (dsp/OwnTubeSat). Parameters use the bus.*
# logical IDs and v6 display text (BusDisplayText.h).
# Look and images shared with RSR Strip (OwnStripLookAndFeel.h, OwnStripAssets).
# Build: plugins/OwnBus/build_ownbus.bat (target OwnBus_VST3)
# ==============================================================================

juce_add_plugin(OwnBus
    COMPANY_NAME "RSR"
    BUNDLE_ID "com.our360.ownbus"

    # Studio One finds the plug-in in saved projects by these two codes: never change them.
    PLUGIN_MANUFACTURER_CODE Our0
    PLUGIN_CODE OwBs

    PRODUCT_NAME "RSR Bus"

    FORMATS VST3
    VST2_AUTO_ID FALSE

    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE

    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
)

juce_generate_juce_header(OwnBus)

target_sources(OwnBus
    PRIVATE
        plugins/OwnBus/Source/PluginProcessor.cpp
        plugins/OwnBus/Source/PluginEditor.cpp
        dsp/OwnBusComp.cpp
        dsp/OwnTubeSat.cpp
        shared/OwnHubLink.cpp
        shared/DawTrackContext.cpp
)

target_include_directories(OwnBus
    PRIVATE
        plugins/OwnBus/Source
        plugins/OwnStrip/Source        # OwnStripLookAndFeel.h
        dsp
        shared
)

target_compile_definitions(OwnBus
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(OwnBus
    PRIVATE
        OwnStripAssets
        juce::juce_audio_utils
        juce::juce_dsp

    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

