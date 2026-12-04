cmake_minimum_required(VERSION 3.22)

# ---------------------------------------------------------------------------
#  Peace Monitor - Peace Audio Labs
#  Professional mastering analyzer (VST3) for Windows and macOS.
# ---------------------------------------------------------------------------

set(CMAKE_OSX_DEPLOYMENT_TARGET "10.13" CACHE STRING "Minimum macOS version")
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")   # no VC++ redistributable needed

project(PeaceMonitor VERSION 1.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

option(PEACE_BUILD_TESTS "Build the DSP verification tests" ON)
option(PEACE_BUILD_SNAPSHOT "Build the GUI screenshot tool (development only)" OFF)
set(PEACE_JUCE_DIR "" CACHE PATH "Optional local JUCE checkout (otherwise downloaded automatically)")

# ---------------------------------------------------------------- JUCE
if(PEACE_JUCE_DIR)
    add_subdirectory(${PEACE_JUCE_DIR} JUCE EXCLUDE_FROM_ALL)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG        8.0.15
        GIT_SHALLOW    ON)
    FetchContent_MakeAvailable(JUCE)
endif()

# ---------------------------------------------------------------- Plugin
juce_add_plugin(PeaceMonitor
    PRODUCT_NAME                "Peace Monitor"
    COMPANY_NAME                "Peace Audio Labs"
    COMPANY_COPYRIGHT           "Copyright (c) Peace Audio Labs"
    BUNDLE_ID                   com.peaceaudio.peacemonitor
    PLUGIN_MANUFACTURER_CODE    Pcau
    PLUGIN_CODE                 Pmon
    DESCRIPTION                 "Professional mastering analyzer"
    FORMATS                     VST3 AU                       # AU is only built on macOS
    AU_MAIN_TYPE                kAudioUnitType_Effect
    VST3_CATEGORIES             Fx Analyzer
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE)

juce_generate_juce_header(PeaceMonitor)

set(PEACE_SOURCES
    Source/PluginProcessor.cpp
    Source/PluginEditor.cpp
    Source/gui/AnalysisHub.cpp
    Source/gui/Views.cpp
    Source/gui/Panels.cpp)

target_sources(PeaceMonitor PRIVATE ${PEACE_SOURCES})

# ---------------------------------------------------------------- Fonts
# Open-source fonts (SIL OFL) are downloaded once from the official Google Fonts
# repository, pinned to a commit and verified with SHA-256.
set(PEACE_GF "https://raw.githubusercontent.com/google/fonts/659809eda7ec80537c26fcc286990c183a71dab0/ofl" CACHE STRING "Font source")
set(PEACE_FONTS
    "barlow/Barlow-Light.ttf|20b1375c0c6606701867bf34c7cc97f44087850567a36587d25abb9510b183cc"
    "barlow/Barlow-Regular.ttf|95aa02c7c43096e0dd44d787ba6216864a67157e402adab59b35572e0c1577ea"
    "barlow/Barlow-Medium.ttf|f8906f762cb73dca441da034bc363b2d8e2e68bc10d5c05e58717646c20cc4b4"
    "barlow/Barlow-SemiBold.ttf|86577cb32f8abe3673db53ca0f4221e6856751a4f6730c867e00f720f8bb1fc5"
    "greatvibes/GreatVibes-Regular.ttf|8d509802186f1b51572531ecf313e8098f9a5bfdfaca93f0c9b34467f9982d15")
foreach(entry IN LISTS PEACE_FONTS)
    string(REPLACE "|" ";" parts "${entry}")
    list(GET parts 0 rel)
    list(GET parts 1 hash)
    get_filename_component(fname "${rel}" NAME)
    set(dest "${CMAKE_CURRENT_SOURCE_DIR}/Resources/fonts/${fname}")
    if(EXISTS "${dest}")
        file(SHA256 "${dest}" have)
        if(NOT have STREQUAL hash)
            file(REMOVE "${dest}")
        endif()
    endif()
    if(NOT EXISTS "${dest}")
        message(STATUS "Downloading font ${fname}")
        file(DOWNLOAD "${PEACE_GF}/${rel}" "${dest}.part" EXPECTED_HASH SHA256=${hash} TLS_VERIFY ON STATUS st)
        list(GET st 0 code)
        if(NOT code EQUAL 0)
            file(REMOVE "${dest}.part")
            message(FATAL_ERROR "Could not download ${fname}: ${st}")
        endif()
        file(RENAME "${dest}.part" "${dest}")
    endif()
endforeach()

# ---------------------------------------------------------------- Assets
set(PEACE_ASSETS
    Resources/fonts/Barlow-Light.ttf
    Resources/fonts/Barlow-Regular.ttf
    Resources/fonts/Barlow-Medium.ttf
    Resources/fonts/Barlow-SemiBold.ttf
    Resources/fonts/GreatVibes-Regular.ttf)

# Drop your real handwritten signature as Resources/signature.png (transparent PNG)
# and it will replace the typeset signature automatically.
set(PEACE_CUSTOM_SIGNATURE 0)
if(EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/signature.png")
    list(APPEND PEACE_ASSETS Resources/signature.png)
    set(PEACE_CUSTOM_SIGNATURE 1)
endif()

# Official NP logo (transparent PNG). If missing, a vector monogram is drawn instead.
# Accepts Resources/logo.png or Resources/Logo_Oficial.png (embedded as "logo_png").
set(PEACE_CUSTOM_LOGO 0)
foreach(candidate logo.png Logo_Oficial.png "Logo Oficial.png")
    if(NOT PEACE_CUSTOM_LOGO AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/Resources/${candidate}")
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/Resources/${candidate}" "${CMAKE_CURRENT_BINARY_DIR}/branding/logo.png" COPYONLY)
        list(APPEND PEACE_ASSETS "${CMAKE_CURRENT_BINARY_DIR}/branding/logo.png")
        set(PEACE_CUSTOM_LOGO 1)
    endif()
endforeach()

juce_add_binary_data(PeaceMonitorAssets SOURCES ${PEACE_ASSETS})
set_target_properties(PeaceMonitorAssets PROPERTIES POSITION_INDEPENDENT_CODE ON)

set(PEACE_DEFINITIONS
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    JUCE_REPORT_APP_USAGE=0
    PEACE_CUSTOM_SIGNATURE=${PEACE_CUSTOM_SIGNATURE}
    PEACE_CUSTOM_LOGO=${PEACE_CUSTOM_LOGO})

target_compile_definitions(PeaceMonitor PUBLIC ${PEACE_DEFINITIONS})

target_link_libraries(PeaceMonitor
    PRIVATE
        PeaceMonitorAssets
        juce::juce_audio_processors
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# ---------------------------------------------------------------- Installers
# macOS: dist/PeaceMonitor-<version>-macOS-Installer.pkg (VST3 + AU, removes the quarantine flag)
# Windows: dist/PeaceMonitor-<version>-Windows-Installer.exe (VST3 + uninstaller, Inno Setup)
option(PEACE_BUILD_INSTALLER "Build the installer for the current platform" ON)

if(PEACE_BUILD_INSTALLER AND APPLE AND TARGET PeaceMonitor_AU AND TARGET PeaceMonitor_VST3)
    add_custom_target(PeaceMonitorInstaller ALL
        COMMAND /bin/bash "${CMAKE_CURRENT_SOURCE_DIR}/packaging/macos/build_installer.sh"
                "${CMAKE_CURRENT_BINARY_DIR}/PeaceMonitor_artefacts/$<CONFIG>"
                "${PROJECT_VERSION}"
                "${CMAKE_CURRENT_SOURCE_DIR}/dist"
        COMMENT "Building the macOS installer"
        VERBATIM)
    add_dependencies(PeaceMonitorInstaller PeaceMonitor_VST3 PeaceMonitor_AU)
endif()

if(PEACE_BUILD_INSTALLER AND WIN32 AND TARGET PeaceMonitor_VST3)
    find_program(PEACE_ISCC ISCC PATHS
        "C:/Program Files (x86)/Inno Setup 6" "C:/Program Files/Inno Setup 6"
        "C:/Program Files/Inno Setup 7" "C:/Program Files (x86)/Inno Setup 7")
    if(NOT PEACE_ISCC)
        # Portable Inno Setup compiler from NuGet (no installation needed)
        set(_inno_pkg "${CMAKE_CURRENT_BINARY_DIR}/innosetup.nupkg")
        set(_inno_dir "${CMAKE_CURRENT_BINARY_DIR}/innosetup")
        if(NOT EXISTS "${_inno_dir}")
            message(STATUS "Downloading the Inno Setup compiler")
            file(DOWNLOAD "https://www.nuget.org/api/v2/package/Tools.InnoSetup/7.1.0" "${_inno_pkg}"
                 TLS_VERIFY ON STATUS _inno_status)
            list(GET _inno_status 0 _inno_code)
            if(_inno_code EQUAL 0)
                file(ARCHIVE_EXTRACT INPUT "${_inno_pkg}" DESTINATION "${_inno_dir}")
            endif()
        endif()
        file(GLOB_RECURSE _iscc_found "${_inno_dir}/ISCC.exe")
        if(_iscc_found)
            list(GET _iscc_found 0 _iscc_first)
            set(PEACE_ISCC "${_iscc_first}" CACHE FILEPATH "Inno Setup compiler" FORCE)
        endif()
    endif()
    if(PEACE_ISCC)
        message(STATUS "Windows installer will be built with ${PEACE_ISCC}")
        add_custom_target(PeaceMonitorInstaller ALL
            COMMAND "${PEACE_ISCC}" /Q
                    "/DAppVersion=${PROJECT_VERSION}"
                    "/DSrcDir=${CMAKE_CURRENT_BINARY_DIR}/PeaceMonitor_artefacts/$<CONFIG>/VST3"
                    "/O${CMAKE_CURRENT_SOURCE_DIR}/dist"
                    "${CMAKE_CURRENT_SOURCE_DIR}/packaging/windows/PeaceMonitor.iss"
            COMMENT "Building the Windows installer"
            VERBATIM)
        add_dependencies(PeaceMonitorInstaller PeaceMonitor_VST3)
    else()
        message(WARNING "Inno Setup not found: the Windows installer will not be built")
    endif()
endif()

# ---------------------------------------------------------------- DSP tests (no JUCE needed)
if(PEACE_BUILD_TESTS)
    add_executable(PeaceMonitorDspTests Tests/DspTests.cpp)
    target_include_directories(PeaceMonitorDspTests PRIVATE Source)
    enable_testing()
    add_test(NAME dsp COMMAND PeaceMonitorDspTests)
endif()

# ---------------------------------------------------------------- GUI screenshot tool
if(PEACE_BUILD_SNAPSHOT)
    juce_add_console_app(PeaceMonitorSnapshot PRODUCT_NAME "PeaceMonitorSnapshot")
    juce_generate_juce_header(PeaceMonitorSnapshot)
    target_sources(PeaceMonitorSnapshot PRIVATE Tests/Snapshot.cpp ${PEACE_SOURCES})
    target_compile_definitions(PeaceMonitorSnapshot PRIVATE ${PEACE_DEFINITIONS}
        JucePlugin_Name="Peace Monitor" JucePlugin_VersionString="${PROJECT_VERSION}" PEACE_SNAPSHOT=1)
    target_link_libraries(PeaceMonitorSnapshot PRIVATE PeaceMonitorAssets
        juce::juce_audio_processors juce::juce_dsp juce::juce_recommended_config_flags)
endif()
