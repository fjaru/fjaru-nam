cmake_minimum_required(VERSION 3.22)

# fjaru-nam: a stereo Neural Amp Modeler (NAM, A2) loader: one model per channel.
# Copy it to start a new plugin: see README.md, "A new plugin from the template".
# The version: year month day + that day's count (2612181 = 2026-12-18, the first). Bump per release.
set(FJARU_VERSION 2612181)
string(SUBSTRING ${FJARU_VERSION} 0 2 _yy)
string(SUBSTRING ${FJARU_VERSION} 2 4 _mmdd)
string(SUBSTRING ${FJARU_VERSION} 6 -1 _n)
project(FJARU_NAM VERSION ${_yy}.${_mmdd}.${_n} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(FJARU_BUILD_TOOLS "Build the editor snapshot test" ON)

add_subdirectory(libs/JUCE EXCLUDE_FROM_ALL)

juce_add_plugin(FjaruNam
    COMPANY_NAME "fjaru"
    PLUGIN_MANUFACTURER_CODE Fjru       # 4 chars, at least one upper-case (the same in every fjaru plugin)
    PLUGIN_CODE Fjn1                    # 4 chars, exactly one upper-case: NEW for every plugin
    FORMATS VST3 Standalone
    PRODUCT_NAME "fjaru-nam"
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES Fx
    COPY_PLUGIN_AFTER_BUILD FALSE
    NEEDS_WEB_BROWSER FALSE
    NEEDS_CURL FALSE)

target_sources(FjaruNam PRIVATE
    src/PluginProcessor.cpp
    src/PluginEditor.cpp
    src/Rack.cpp
    src/RackSurface.cpp
    src/AmpEngine.cpp
    src/Tone.cpp
    src/StageTabs.cpp
    src/SectionBar.cpp
    src/Textures.cpp
    src/Crackle.cpp)
target_include_directories(FjaruNam PRIVATE src)

# The shared interface kit (a sibling folder, ../fjaru-ui).
set(FJARU_UI_DIR "${CMAKE_SOURCE_DIR}/../fjaru-ui" CACHE PATH "The fjaru-ui kit")
include(${FJARU_UI_DIR}/fjaru-ui.cmake)
fjaru_ui_add(FjaruNam)

target_compile_definitions(FjaruNam PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(FjaruNam
    PRIVATE
        nam_headers
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# The NAM engine (NeuralAmpModelerCore, MIT, libs/NeuralAmpModelerCore): A2 fast path on, float samples.
# Its architectures register themselves through static objects, which a linker drops from any
# static library nothing references directly (the plugin's SharedCode is one). So the engine's
# object files go straight into every final binary (VST3, Standalone, the tests and tools), and
# the plugin's own code only gets the headers.
set(NAM_DIR "${CMAKE_SOURCE_DIR}/libs/NeuralAmpModelerCore")
file(GLOB NAM_SOURCES "${NAM_DIR}/NAM/*.cpp" "${NAM_DIR}/NAM/*/*.cpp" "${NAM_DIR}/NAM/*/*/*.cpp")
add_library(nam_headers INTERFACE)
target_include_directories(nam_headers INTERFACE "${NAM_DIR}" "${NAM_DIR}/NAM")
target_include_directories(nam_headers SYSTEM INTERFACE "${NAM_DIR}/Dependencies/eigen" "${NAM_DIR}/Dependencies/nlohmann")
target_compile_definitions(nam_headers INTERFACE NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
target_compile_features(nam_headers INTERFACE cxx_std_20)
if(MSVC)
    target_compile_definitions(nam_headers INTERFACE NOMINMAX WIN32_LEAN_AND_MEAN)
endif()
add_library(nam_core OBJECT ${NAM_SOURCES})
target_link_libraries(nam_core PUBLIC nam_headers)
set_target_properties(nam_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    target_compile_options(nam_core PRIVATE "$<$<CONFIG:Release>:/O2>")
else()
    target_compile_options(nam_core PRIVATE "$<$<CONFIG:Release>:-O3>")
endif()
foreach(binary FjaruNam_VST3 FjaruNam_Standalone)
    if(TARGET ${binary})
        target_sources(${binary} PRIVATE $<TARGET_OBJECTS:nam_core>)
    endif()
endforeach()

# Renders a stereo test signal through two copies of a model (left, right) and times it.
if(FJARU_BUILD_TOOLS)
    add_executable(fjaru_nam_render tools/NamRender.cpp)
    target_link_libraries(fjaru_nam_render PRIVATE nam_core)
    add_executable(fjaru_nam_align tools/NamAlign.cpp)
    target_link_libraries(fjaru_nam_align PRIVATE nam_core)
    add_executable(fjaru_nam_hot tools/NamHot.cpp)
    target_link_libraries(fjaru_nam_hot PRIVATE nam_core)
    add_executable(fjaru_nam_process tools/NamProcess.cpp)
    target_link_libraries(fjaru_nam_process PRIVATE nam_core)
endif()

# Renders the editor to PNG and checks the gestures (no host, no window).
if(FJARU_BUILD_TOOLS)
    add_executable(fjaru_editor_snapshot tests/EditorSnapshot.cpp)
    target_include_directories(fjaru_editor_snapshot PRIVATE src $<TARGET_PROPERTY:FjaruNam,INCLUDE_DIRECTORIES>)
    target_compile_definitions(fjaru_editor_snapshot PRIVATE $<TARGET_PROPERTY:FjaruNam,COMPILE_DEFINITIONS>)
    target_compile_features(fjaru_editor_snapshot PRIVATE cxx_std_20)
    target_link_libraries(fjaru_editor_snapshot PRIVATE FjaruNam)
    target_sources(fjaru_editor_snapshot PRIVATE $<TARGET_OBJECTS:nam_core>)
    target_compile_definitions(fjaru_editor_snapshot PRIVATE FJARU_NAM_EXAMPLES="${NAM_DIR}/example_models")

    # The README's sound example (docs/nam-example.mp3): nam_render_example <out.wav> <A.nam> <B.nam>.
    add_executable(nam_render_example tests/RenderExample.cpp)
    target_include_directories(nam_render_example PRIVATE src $<TARGET_PROPERTY:FjaruNam,INCLUDE_DIRECTORIES>)
    target_compile_definitions(nam_render_example PRIVATE $<TARGET_PROPERTY:FjaruNam,COMPILE_DEFINITIONS>)
    target_compile_features(nam_render_example PRIVATE cxx_std_20)
    target_link_libraries(nam_render_example PRIVATE FjaruNam juce::juce_audio_formats)
    target_sources(nam_render_example PRIVATE $<TARGET_OBJECTS:nam_core>)
endif()
