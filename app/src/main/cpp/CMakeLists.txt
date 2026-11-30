cmake_minimum_required(VERSION 3.22)
project(RadiantAndroid LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

set(LYNX_BUILD_APP OFF CACHE BOOL "Do not build the desktop application from Android" FORCE)
add_subdirectory(${CMAKE_CURRENT_LIST_DIR}/../../../../ ${CMAKE_CURRENT_BINARY_DIR}/lynx)
set(RADIANT_REPO_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../../..")

include(FetchContent)
set(JUCE_MODULES_ONLY ON CACHE BOOL "Configure JUCE modules without its desktop app helpers" FORCE)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 51d11a2be6d5c97ccf12b4e5e827006e19f0555a
    GIT_SHALLOW FALSE)
FetchContent_MakeAvailable(JUCE)

# JUCE's AndroidComponentPeer::contains receives peer-space coordinates after
# JUCE's global-scale conversion. The upstream implementation compares those
# coordinates against the unscaled component dimensions, which rejects taps
# near the bottom/right edge when the global UI scale is greater than 1.0.
# Keep this narrow compatibility patch tied to the pinned JUCE revision above.
if(ANDROID)
    set(RADIANT_JUCE_ANDROID_PEER_SOURCE
        "${juce_SOURCE_DIR}/modules/juce_gui_basics/native/juce_Windowing_android.cpp")
    if(NOT EXISTS "${RADIANT_JUCE_ANDROID_PEER_SOURCE}")
        message(FATAL_ERROR "Could not find JUCE Android peer source: ${RADIANT_JUCE_ANDROID_PEER_SOURCE}")
    endif()

    file(READ "${RADIANT_JUCE_ANDROID_PEER_SOURCE}" _radiant_juce_android_peer_source)
    set(_radiant_juce_peer_contains_upstream [=[    bool contains (Point<int> localPos, bool trueIfInAChildWindow) const override
    {
        return isPositiveAndBelow (localPos.x, component.getWidth())
            && isPositiveAndBelow (localPos.y, component.getHeight())
            && ((! trueIfInAChildWindow) || view.callBooleanMethod (ComponentPeerView.containsPoint,
                                                                    (float) localPos.x * scale,
                                                                    (float) localPos.y * scale));
    }]=])
    set(_radiant_juce_peer_contains_fixed [=[    bool contains (Point<int> localPos, bool trueIfInAChildWindow) const override
    {
        const auto peerBounds = getBounds();
        return isPositiveAndBelow (localPos.x, peerBounds.getWidth())
            && isPositiveAndBelow (localPos.y, peerBounds.getHeight())
            && ((! trueIfInAChildWindow) || view.callBooleanMethod (ComponentPeerView.containsPoint,
                                                                    (float) localPos.x * scale,
                                                                    (float) localPos.y * scale));
    }]=])

    string(FIND "${_radiant_juce_android_peer_source}" "${_radiant_juce_peer_contains_fixed}" _radiant_juce_peer_fixed_pos)
    if(_radiant_juce_peer_fixed_pos EQUAL -1)
        string(FIND "${_radiant_juce_android_peer_source}" "${_radiant_juce_peer_contains_upstream}" _radiant_juce_peer_upstream_pos)
        if(_radiant_juce_peer_upstream_pos EQUAL -1)
            message(FATAL_ERROR "JUCE Android peer contains() changed; review the Radiant compatibility patch")
        endif()

        string(REPLACE "${_radiant_juce_peer_contains_upstream}"
                       "${_radiant_juce_peer_contains_fixed}"
                       _radiant_juce_android_peer_source
                       "${_radiant_juce_android_peer_source}")
        file(WRITE "${RADIANT_JUCE_ANDROID_PEER_SOURCE}" "${_radiant_juce_android_peer_source}")
    endif()

        # Give Android touch users larger resize hot zones on the three corners that do not
        # contain the title-bar close button. Keep the normal thin border hit area elsewhere.
        set(RADIANT_JUCE_RESIZE_BORDER_SOURCE
            "${juce_SOURCE_DIR}/modules/juce_gui_basics/layout/juce_ResizableBorderComponent.cpp")
        set(RADIANT_JUCE_RESIZE_WINDOW_SOURCE
            "${juce_SOURCE_DIR}/modules/juce_gui_basics/windows/juce_ResizableWindow.cpp")
        foreach(_radiant_resize_source IN ITEMS "${RADIANT_JUCE_RESIZE_BORDER_SOURCE}" "${RADIANT_JUCE_RESIZE_WINDOW_SOURCE}")
            if(NOT EXISTS "${_radiant_resize_source}")
                message(FATAL_ERROR "Could not find JUCE resize source: ${_radiant_resize_source}")
            endif()
        endforeach()

        file(READ "${RADIANT_JUCE_RESIZE_BORDER_SOURCE}" _radiant_juce_resize_border)
        set(_radiant_juce_resize_zone_marker "// RADIANT: expanded touch corners; top-right remains the normal close-button corner.")
        string(FIND "${_radiant_juce_resize_border}" "${_radiant_juce_resize_zone_marker}" _radiant_juce_resize_zone_patched)
        if(_radiant_juce_resize_zone_patched EQUAL -1)
            set(_radiant_juce_resize_zone_old [=[    int z = 0;

    if (totalSize.contains (position)
         && ! border.subtractedFrom (totalSize).contains (position))
    {
        auto minW = jmax (totalSize.getWidth() / 10, jmin (10, totalSize.getWidth() / 3));

        if (position.x < jmax (border.getLeft(), minW) && border.getLeft() > 0)
            z |= left;
        else if (position.x >= totalSize.getWidth() - jmax (border.getRight(), minW) && border.getRight() > 0)
            z |= right;

        auto minH = jmax (totalSize.getHeight() / 10, jmin (10, totalSize.getHeight() / 3));

        if (position.y < jmax (border.getTop(), minH) && border.getTop() > 0)
            z |= top;
        else if (position.y >= totalSize.getHeight() - jmax (border.getBottom(), minH) && border.getBottom() > 0)
            z |= bottom;
    }

    return Zone (z);]=])
            set(_radiant_juce_resize_zone_new [=[    // RADIANT: expanded touch corners; top-right remains the normal close-button corner.
    constexpr int cornerResizeHotbox = 40;
    if (totalSize.contains (position))
    {
        if (position.x < cornerResizeHotbox && position.y < cornerResizeHotbox)
            return Zone (left | top);
        if (position.x < cornerResizeHotbox && position.y >= totalSize.getHeight() - cornerResizeHotbox)
            return Zone (left | bottom);
        if (position.x >= totalSize.getWidth() - cornerResizeHotbox
            && position.y >= totalSize.getHeight() - cornerResizeHotbox)
            return Zone (right | bottom);
    }

    int z = 0;
    if (totalSize.contains (position)
         && ! border.subtractedFrom (totalSize).contains (position))
    {
        auto minW = jmax (totalSize.getWidth() / 10, jmin (10, totalSize.getWidth() / 3));

        if (position.x < jmax (border.getLeft(), minW) && border.getLeft() > 0)
            z |= left;
        else if (position.x >= totalSize.getWidth() - jmax (border.getRight(), minW) && border.getRight() > 0)
            z |= right;

        auto minH = jmax (totalSize.getHeight() / 10, jmin (10, totalSize.getHeight() / 3));

        if (position.y < jmax (border.getTop(), minH) && border.getTop() > 0)
            z |= top;
        else if (position.y >= totalSize.getHeight() - jmax (border.getBottom(), minH) && border.getBottom() > 0)
            z |= bottom;
    }

    return Zone (z);]=])
            string(FIND "${_radiant_juce_resize_border}" "${_radiant_juce_resize_zone_old}" _radiant_juce_resize_zone_upstream)
            if(_radiant_juce_resize_zone_upstream EQUAL -1)
                message(FATAL_ERROR "JUCE resize-zone implementation changed; review the Radiant corner resize patch")
            endif()
            string(REPLACE "${_radiant_juce_resize_zone_old}" "${_radiant_juce_resize_zone_new}"
                           _radiant_juce_resize_border "${_radiant_juce_resize_border}")
            set(_radiant_juce_resize_hit_old [=[bool ResizableBorderComponent::hitTest (int x, int y)
{
    return ! borderSize.subtractedFrom (getLocalBounds()).contains (x, y);
}]=])
            set(_radiant_juce_resize_hit_new [=[bool ResizableBorderComponent::hitTest (int x, int y)
{
    const auto bounds = getLocalBounds();
    constexpr int cornerResizeHotbox = 40;
    const bool closeButtonCorner = x >= bounds.getWidth() - cornerResizeHotbox && y < cornerResizeHotbox;
    if (closeButtonCorner)
        return false; // Keep the entire top-right target clear for the close button.
    const bool expandedCorner = (x < cornerResizeHotbox && y < cornerResizeHotbox)
                             || (x < cornerResizeHotbox && y >= bounds.getHeight() - cornerResizeHotbox)
                             || (x >= bounds.getWidth() - cornerResizeHotbox && y >= bounds.getHeight() - cornerResizeHotbox);
    return bounds.contains (x, y) && (expandedCorner || ! borderSize.subtractedFrom (bounds).contains (x, y));
}]=])
            string(FIND "${_radiant_juce_resize_border}" "${_radiant_juce_resize_hit_old}" _radiant_juce_resize_hit_upstream)
            if(_radiant_juce_resize_hit_upstream EQUAL -1)
                message(FATAL_ERROR "JUCE resize hitTest implementation changed; review the Radiant corner resize patch")
            endif()
            string(REPLACE "${_radiant_juce_resize_hit_old}" "${_radiant_juce_resize_hit_new}"
                           _radiant_juce_resize_border "${_radiant_juce_resize_border}")
            file(WRITE "${RADIANT_JUCE_RESIZE_BORDER_SOURCE}" "${_radiant_juce_resize_border}")
        endif()

        file(READ "${RADIANT_JUCE_RESIZE_WINDOW_SOURCE}" _radiant_juce_resize_window)
        set(_radiant_juce_resize_front_marker "// RADIANT: corner hot zones must receive touches before the window content.")
        string(FIND "${_radiant_juce_resize_window}" "${_radiant_juce_resize_front_marker}" _radiant_juce_resize_front_patched)
        if(_radiant_juce_resize_front_patched EQUAL -1)
            set(_radiant_juce_resize_back_old "        resizableBorder->toBack();")
            set(_radiant_juce_resize_back_new "        // RADIANT: corner hot zones must receive touches before the window content.\n        resizableBorder->toFront (false);")
            string(FIND "${_radiant_juce_resize_window}" "${_radiant_juce_resize_back_old}" _radiant_juce_resize_back_upstream)
            if(_radiant_juce_resize_back_upstream EQUAL -1)
                message(FATAL_ERROR "JUCE resize stacking changed; review the Radiant corner resize patch")
            endif()
            string(REPLACE "${_radiant_juce_resize_back_old}" "${_radiant_juce_resize_back_new}"
                           _radiant_juce_resize_window "${_radiant_juce_resize_window}")
            file(WRITE "${RADIANT_JUCE_RESIZE_WINDOW_SOURCE}" "${_radiant_juce_resize_window}")
        endif()

    
endif()

set(RADIANT_ANDROID_APP_SOURCES
    src/platform/FileTypes.cpp
    src/platform/CrashGuard.cpp
    src/platform/Paths.cpp
    src/platform/Package.cpp
    src/platform/NativeEmbed.cpp
    src/platform/LinuxRealtime.cpp
    src/engine/AudioEngine.cpp
    src/engine/ChannelRackProcessor.cpp
    src/engine/Metronome.cpp
    src/engine/SampleLibrary.cpp
    src/engine/WavPackFormat.cpp
    src/engine/Mp3Format.cpp
    src/engine/ProjectFile.cpp
    src/engine/ProjectPackage.cpp
    src/engine/SessionPack.cpp
    src/engine/LiveLink.cpp
    src/engine/LiveSessions.cpp
    src/engine/MediaPack.cpp
    src/engine/LiveTest.cpp
    src/engine/PluginHost.cpp
    src/engine/PluginSandbox.cpp
    src/engine/SandboxWorker.cpp
    src/engine/ClapFormat.cpp
    src/engine/Vst2Format.cpp
    src/engine/FlStudio.cpp
    src/engine/Exporter.cpp
    src/engine/FlStudioExport.cpp
    src/engine/StreamPrefetcher.cpp
    src/engine/MidiFileIo.cpp
    src/engine/AudioLogger.cpp
    src/engine/MidiSyncIo.cpp
    src/engine/PreviewPlayer.cpp
    src/ui/SessionDialogs.cpp
    src/ui/LiveSessionUi.cpp
    src/ui/LiveChat.cpp
    src/ui/MainComponent.cpp
    src/ui/ChannelRackComponent.cpp
    src/ui/PianoRollComponent.cpp
    src/ui/PlaylistComponent.cpp
    src/ui/PatternBlocksView.cpp
    src/ui/MixerComponent.cpp
    src/ui/QuickPick.cpp
    src/ui/PluginWindow.cpp
    src/ui/PluginPresetMenu.cpp
    src/ui/ProjectLoading.cpp
    src/ui/WindowOwner.cpp
    src/ui/ParametricEqEditor.cpp
    src/ui/FacetEqEditor.cpp
    src/ui/ProEditors.cpp
    src/ui/PluginHeader.cpp
    src/ui/PluginSkin.cpp
    src/ui/PluginEditors.cpp
    src/ui/PatcherEditor.cpp
    src/ui/DynamicsDisplays.cpp
    src/ui/ExportDialog.cpp
    src/ui/FlStudioExportDialog.cpp
    src/ui/AutoSamplerDialog.cpp
    src/ui/AutomationUi.cpp
    src/ui/ControllerEditors.cpp
    src/ui/MidiOutEditor.cpp
    src/ui/VisualEditors.cpp
    src/ui/FlExtraEditors.cpp
    src/ui/VisualGl.cpp
    src/ui/DanceView.cpp
    src/ui/VideoPlayerView.cpp
    src/ui/WaveTravellerEditor.cpp
    src/ui/NewtoneEditor.cpp
    src/ui/ChannelSettings.cpp
    src/ui/LayerEditor.cpp
    src/ui/Controllers164.cpp
    src/ui/VoltageEditor.cpp
    src/ui/SoundFontEditor.cpp
    src/ui/VfxEditors.cpp
    src/ui/BrowserComponent.cpp
    src/ui/Theme.cpp
    src/ui/ThemeSettings.cpp
    src/ui/ColourPicker.cpp
    src/ui/TrackIcons.cpp
    src/ui/Icons.cpp
    src/ui/I18n.cpp
    src/ui/EditorTools.cpp
    src/ui/Workspace.cpp
    src/ui/ValueControl.cpp
    src/ui/Dialogs.cpp
    src/ui/SetupWizard.cpp
    src/ui/Splash.cpp
    src/ui/HintBar.cpp
    src/ui/Toolbar.cpp
    src/ui/WaveformView.cpp
    src/ui/NoteToolDialogs.cpp
    src/ui/MidiClipboard.cpp
    src/ui/EventEditor.cpp
    src/ui/AudioEditor.cpp
    src/ui/AudioEditorTools.cpp
    src/ui/ToolWindow.cpp
    src/ui/SpeechDialog.cpp
    src/ui/TempoTapper.cpp
    src/ui/LoopStarterWindow.cpp
    src/ui/HistoryPanel.cpp
    src/ui/MissingFilesDialog.cpp
    src/ui/SettingsDialog.cpp
    src/ui/SettingsPages.cpp
    src/ui/PluginManager.cpp
    src/ui/ShortcutManager.cpp
    src/ui/NewProjectDialog.cpp
    src/ui/ClipProperties.cpp
    src/ui/PluginMonitorWindow.cpp
    src/ui/TouchKeyboard.cpp
    src/ui/QuickAddPalette.cpp
    src/ui/PluginPickerView.cpp
    src/ui/PluginThumbs.cpp
    src/ui/PluginPicker.cpp
    src/ui/CrashReporter.cpp
    src/ui/Updater.cpp
    src/ui/StemExtract.cpp)
list(TRANSFORM RADIANT_ANDROID_APP_SOURCES PREPEND "${RADIANT_REPO_ROOT}/")

add_library(radiant_app STATIC ${RADIANT_ANDROID_APP_SOURCES})
target_include_directories(radiant_app PRIVATE
    "${RADIANT_REPO_ROOT}/src"
    "${RADIANT_REPO_ROOT}/third_party/clap/include"
    "${RADIANT_REPO_ROOT}/third_party/onnxruntime")
target_compile_definitions(radiant_app PRIVATE
    JUCE_APPLICATION_NAME_STRING="Radiant"
    JUCE_APPLICATION_VERSION_STRING="0.1.0"
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_MP3AUDIOFORMAT=0
    JUCE_PLUGINHOST_VST3=0
    JUCE_PLUGINHOST_LV2=0
    JUCE_PLUGINHOST_AU=0
    JUCE_PLUGINHOST_ARA=0
    JUCE_USE_ANDROID_OPENSLES=0
    JUCE_USE_ANDROID_OBOE=1)
target_link_libraries(radiant_app PUBLIC
    lynx_core
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_opengl)

add_library(radiant SHARED RadiantJni.cpp)
target_compile_definitions(radiant PRIVATE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_USE_ANDROID_OPENSLES=0
    JUCE_USE_ANDROID_OBOE=1
    JUCE_APPLICATION_NAME_STRING="Radiant"
    JUCE_APPLICATION_VERSION_STRING="0.1.0")
target_link_libraries(radiant PRIVATE
    radiant_app
    lynx_core
    juce::juce_audio_utils
    juce::juce_audio_processors
    juce::juce_dsp
    juce::juce_opengl
    log android EGL GLESv3)
