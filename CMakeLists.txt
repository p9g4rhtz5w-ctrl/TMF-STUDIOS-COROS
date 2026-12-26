cmake_minimum_required(VERSION 3.22)
project(TMF_STUDIOS_COROS VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    add_compile_options(/utf-8 /MP)
endif()
# Runtime de MSVC estatico: el plugin no exige instalar el redistribuible
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

set(JUCE_DIR_LOCAL "" CACHE PATH "Carpeta de JUCE (vacio = descargar)")
if(JUCE_DIR_LOCAL)
    add_subdirectory("${JUCE_DIR_LOCAL}" JUCE)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                         GIT_TAG 2c30378c68f3a28774cb91b27bd2321992767d96)   # version probada (JUCE 9)
    FetchContent_MakeAvailable(JUCE)
endif()

option(TMF_BUILD_TESTS "Compilar las pruebas" ON)

set(TMF_SOURCES
    Source/PluginProcessor.cpp Source/PluginEditor.cpp Source/Parameters.cpp
    Source/Audio/PitchDetector.cpp Source/Audio/VocalLayers.cpp
    Source/Audio/HarmonyEngine.cpp Source/Audio/ChoirEngine.cpp
    Source/DSP/ADSRProcessor.cpp Source/DSP/FilterProcessor.cpp Source/DSP/ModulationProcessor.cpp
    Source/DSP/ReverbProcessor.cpp Source/DSP/DelayProcessor.cpp Source/DSP/ChorusProcessor.cpp
    Source/DSP/SaturationProcessor.cpp Source/DSP/StereoProcessor.cpp
    Source/Presets/PresetManager.cpp Source/UI/SettingsPanel.cpp)

juce_add_binary_data(TMFAssets SOURCES Assets/titulo.png Assets/firma.png)

# Dos plugins del mismo codigo: instrumento (MIDI) y efecto (pista de voz)
function(tmf_plugin target product code is_synth category)
    juce_add_plugin(${target}
        PRODUCT_NAME "${product}"
        COMPANY_NAME "TMF Studios"
        BUNDLE_ID "com.tmfstudios.${target}"
        PLUGIN_MANUFACTURER_CODE TmfS
        PLUGIN_CODE ${code}
        FORMATS VST3 Standalone
        IS_SYNTH ${is_synth}
        NEEDS_MIDI_INPUT TRUE
        VST3_CATEGORIES ${category}
        MICROPHONE_PERMISSION_ENABLED TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE)
    target_sources(${target} PRIVATE ${TMF_SOURCES})
    target_include_directories(${target} PRIVATE Source)
    target_compile_definitions(${target} PUBLIC
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0
        JUCE_DISPLAY_SPLASH_SCREEN=0 JUCE_USE_MP3AUDIOFORMAT=1 TMF_IS_INSTRUMENT=$<BOOL:${is_synth}>)
    if(UNIX AND NOT APPLE)
        target_compile_definitions(${target} PUBLIC
            JUCE_USE_XRANDR=0 JUCE_USE_XINERAMA=0 JUCE_USE_XCURSOR=0 JUCE_USE_XINPUT=0 JUCE_USE_XRENDER=0 JUCE_ALSA=0)
    endif()
    target_link_libraries(${target}
        PRIVATE TMFAssets juce::juce_audio_utils juce::juce_dsp
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endfunction()

tmf_plugin(TMFCoros "TMF STUDIOS COROS" Tmfc TRUE Instrument)
tmf_plugin(TMFCorosFX "TMF STUDIOS COROS FX" Tmfx FALSE Fx)

if(TMF_BUILD_TESTS)
    juce_add_console_app(TMFTests PRODUCT_NAME "TMFTests")
    target_sources(TMFTests PRIVATE Tests/TestMain.cpp)
    target_include_directories(TMFTests PRIVATE Source)
    target_compile_definitions(TMFTests PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(TMFTests PRIVATE TMFCoros juce::juce_audio_processors)
endif()
