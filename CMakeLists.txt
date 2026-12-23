cmake_minimum_required(VERSION 3.22)

project(MusicShow VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_subdirectory(tools/JUCE-8.0.15 JUCE)

juce_add_gui_app(MusicShow
    PRODUCT_NAME "MusicShow"
    COMPANY_NAME "MusicShow"
    BUNDLE_ID "com.musicshow.player"
    VERSION "1.0.0"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/Source/Resources/AppIcon.png")

juce_generate_juce_header(MusicShow)

target_sources(MusicShow PRIVATE
    Source/Main.cpp
    Source/Core/SampleFifo.cpp
    Source/Core/SpectrumAnalyzer.cpp
    Source/Core/PresetStore.cpp
    Source/Core/VideoBackground.cpp
    Source/Core/EffectPresetStore.cpp
    Source/Core/PlaylistStore.cpp
    Source/Core/DanmakuStore.cpp
    Source/Audio/AudioEngine.cpp
    Source/Visual/VisualizerLayer.cpp
    Source/Visual/LayerRegistry.cpp
    Source/Visual/VisualizerRenderer.cpp
    Source/Visual/DanmakuPattern.cpp
    Source/Visual/DanmakuEngine.cpp
    Source/Visual/DanmakuGame.cpp
    Source/Visual/CharacterSprite.cpp
    Source/Visual/Layers/BuiltinLayers.cpp
    Source/Visual/Layers/DanmakuLayer.cpp
    Source/UI/AppLookAndFeel.cpp
    Source/UI/AppIcons.cpp
    Source/UI/VisualizerCanvas.cpp
    Source/UI/ParamWidgets.cpp
    Source/UI/SidePanels.cpp
    Source/UI/EffectGallery.cpp
    Source/UI/PresetGallery.cpp
    Source/UI/DanmakuDialog.cpp
    Source/UI/AppearanceDialog.cpp
    Source/UI/ExportDialog.cpp
    Source/UI/MainComponent.cpp
    Source/Export/VideoExporter.cpp)

target_include_directories(MusicShow PRIVATE Source)

target_compile_definitions(MusicShow PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_MODAL_LOOPS_PERMITTED=1
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:MusicShow,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:MusicShow,JUCE_VERSION>")

target_link_libraries(MusicShow PRIVATE
    juce::juce_audio_basics
    juce::juce_audio_devices
    juce::juce_audio_formats
    juce::juce_dsp
    juce::juce_gui_extra
    juce::juce_recommended_config_flags)

if (MSVC)
    target_compile_options(MusicShow PRIVATE /utf-8)
endif()

if (MINGW)
    target_compile_options(MusicShow PRIVATE -fms-extensions -Wno-error)
    target_link_libraries(MusicShow PRIVATE
        ole32 oleaut32 uuid winmm ws2_32 shell32 gdi32 user32 comdlg32
        uxtheme d2d1 dwrite dxgi d3d11 dcomp shlwapi version wininet imm32
        rstrtmgr setupapi dwmapi comctl32 shcore sapi oleacc secur32
        crypt32 iphlpapi winhttp advapi32 dbghelp ksguid ksuser)
endif()
