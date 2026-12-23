cmake_minimum_required(VERSION 3.22)
project(SacaNotas VERSION 0.1.0)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

include(FetchContent)
FetchContent_Declare(JUCE GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
                     GIT_TAG 8.0.14 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

# IS_SYNTH + Instrument: hace que FL Studio lo cargue en el Channel Rack
juce_add_plugin(SacaNotas
    PRODUCT_NAME "MIDI Extractor"
    COMPANY_NAME "Felipe"
    PLUGIN_MANUFACTURER_CODE Feli
    PLUGIN_CODE Sano
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument)

file(DOWNLOAD https://raw.githubusercontent.com/spotify/basic-pitch/main/basic_pitch/saved_models/icassp_2022/nmp.onnx
     ${CMAKE_BINARY_DIR}/nmp.onnx TLS_VERIFY ON)
juce_add_binary_data(Modelo SOURCES ${CMAKE_BINARY_DIR}/nmp.onnx)
FetchContent_Declare(ort URL https://github.com/microsoft/onnxruntime/releases/download/v1.22.0/onnxruntime-win-x64-1.22.0.zip)
FetchContent_MakeAvailable(ort)
target_include_directories(SacaNotas PRIVATE ${ort_SOURCE_DIR}/include)

target_sources(SacaNotas PRIVATE Source/Plugin.cpp)
target_compile_definitions(SacaNotas PUBLIC
    JUCE_USE_MP3AUDIOFORMAT=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SacaNotas PRIVATE Modelo juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags)

add_custom_command(TARGET SacaNotas_VST3 POST_BUILD COMMAND ${CMAKE_COMMAND} -E copy
    ${ort_SOURCE_DIR}/lib/onnxruntime.dll $<TARGET_FILE_DIR:SacaNotas_VST3> VERBATIM)
