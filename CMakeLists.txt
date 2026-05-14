cmake_minimum_required(VERSION 3.25)

# ── Pamplejuce cmake helpers ──────────────────────────────────────────────────
list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(PamplejuceVersion)
include(CPM)
include(PamplejuceMacOS)
include(JUCEDefaults)

# ── Project identity ──────────────────────────────────────────────────────────
set(PROJECT_NAME  "TextToMIDI")
set(PRODUCT_NAME  "Text To MIDI")
set(COMPANY_NAME  "1032 Studios")
set(BUNDLE_ID     "com.1032studios.texttomidi")
set(FORMATS       Standalone VST3)

set(CMAKE_POLICY_DEFAULT_CMP0141        NEW      CACHE STRING "" FORCE)
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT Embedded CACHE STRING "" FORCE)

project(${PROJECT_NAME} VERSION ${CURRENT_VERSION})

include(PamplejuceLog)

# ── JUCE ──────────────────────────────────────────────────────────────────────
add_subdirectory("../JUCE" "${CMAKE_BINARY_DIR}/JUCE")

# ── Core library — zero JUCE dependencies, fully testable ────────────────────
# All text analysis and music generation logic lives here.
# Tests link against this target only — no JuceHeader.h needed in tests.
file(GLOB_RECURSE CoreFiles CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/core/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/core/*.h")
add_library(TextToMIDICore STATIC ${CoreFiles})
target_include_directories(TextToMIDICore PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/source/core")
target_compile_features(TextToMIDICore PUBLIC cxx_std_20)
if(MSVC)
    target_compile_options(TextToMIDICore PRIVATE /Zc:__cplusplus)
endif()

# ── JUCE plugin target ────────────────────────────────────────────────────────
juce_add_plugin("${PROJECT_NAME}"
    COMPANY_NAME              "${COMPANY_NAME}"
    BUNDLE_ID                 "${BUNDLE_ID}"
    COPY_PLUGIN_AFTER_BUILD   TRUE

    PLUGIN_MANUFACTURER_CODE  TosS   # 1032 Studios — register at steinberg.net if publishing
    PLUGIN_CODE               TtMI   # Unique 4-char code for this plugin
    FORMATS                   "${FORMATS}"
    PRODUCT_NAME              "${PRODUCT_NAME}"

    IS_SYNTH                    TRUE   # Instrument track — universally supported across DAWs
    NEEDS_MIDI_INPUT            FALSE  # We generate MIDI; don't need to receive it
    NEEDS_MIDI_OUTPUT           TRUE   # We produce MIDI for the host
    IS_MIDI_EFFECT              FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE   # Text editor inside plugin needs keyboard
    VST3_CATEGORIES             "Instrument|Synth"
    COMPANY_COPYRIGHT           "Copyright 2025 1032 Studios"
)

juce_generate_juce_header("${PROJECT_NAME}")

# ── Shared code — plugin-specific sources (JUCE-dependent) ───────────────────
add_library(SharedCode INTERFACE)
include(SharedCodeDefaults)

file(GLOB_RECURSE PluginFiles CONFIGURE_DEPENDS
    "${CMAKE_CURRENT_SOURCE_DIR}/source/plugin/*.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/plugin/*.h")
target_sources(SharedCode INTERFACE ${PluginFiles})

# Both source trees visible to plugin sources
target_include_directories(SharedCode INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/source/plugin"
    "${CMAKE_CURRENT_SOURCE_DIR}/source/core")

include(XcodePrettify)

target_compile_definitions(SharedCode
    INTERFACE
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    CMAKE_BUILD_TYPE="${CMAKE_BUILD_TYPE}"
    VERSION="${CURRENT_VERSION}"
    PRODUCT_NAME_WITHOUT_VERSION="Text To MIDI"
)

target_link_libraries(SharedCode
    INTERFACE
    TextToMIDICore
    juce_audio_utils
    juce_audio_processors
    juce_gui_basics
    juce_gui_extra
    juce_core
    juce::juce_recommended_config_flags
    juce::juce_recommended_lto_flags
    juce::juce_recommended_warning_flags)

target_link_libraries("${PROJECT_NAME}" PRIVATE SharedCode)

include(PamplejuceIPP)

# Tests require network access (Catch2 download via CPM).
# If SSL issues prevent download, run: git config --global http.sslVerify false
# then re-enable the line below and reconfigure.
# include(Tests)

# include(Benchmarks)  # add when benchmarks are needed
include(GitHubENV)

# ── CMU Pronouncing Dictionary — copy to all build outputs ────────────────────
set(CMUDICT_SRC "${CMAKE_CURRENT_SOURCE_DIR}/cmudict/cmudict.dict")

# Standalone: copy next to the .exe so findCmuDictFile() finds it immediately
add_custom_command(TARGET ${PROJECT_NAME}_Standalone POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy "${CMUDICT_SRC}"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}_Standalone>/cmudict.dict"
    COMMENT "Copying cmudict.dict → Standalone output"
    VERBATIM)

# VST3 (build tree): copy into Contents/Resources/ inside the .vst3 bundle
add_custom_command(TARGET ${PROJECT_NAME}_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory
            "$<TARGET_FILE_DIR:${PROJECT_NAME}_VST3>/../../Resources"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMUDICT_SRC}"
            "$<TARGET_FILE_DIR:${PROJECT_NAME}_VST3>/../../Resources/cmudict.dict"
    COMMENT "Copying cmudict.dict → VST3 bundle (build tree)"
    VERBATIM)

# VST3 (installed): JUCE copies the .vst3 bundle to the system VST3 folder;
# mirror the Resources copy to that same location
set(VST3_INSTALL_RESOURCES
    "C:/Program Files/Common Files/VST3/${PRODUCT_NAME}.vst3/Contents/Resources")
add_custom_command(TARGET ${PROJECT_NAME}_VST3 POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E make_directory "${VST3_INSTALL_RESOURCES}"
    COMMAND ${CMAKE_COMMAND} -E copy "${CMUDICT_SRC}"
            "${VST3_INSTALL_RESOURCES}/cmudict.dict"
    COMMENT "Copying cmudict.dict → installed VST3 Resources"
    VERBATIM)
