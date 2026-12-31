cmake_minimum_required(VERSION 3.12)

project(audio_toolkit LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AUDIO_TOOLKIT_BUILD_TESTS "Build native tests" OFF)
option(AUDIO_TOOLKIT_BUILD_EXAMPLES "Build native examples" OFF)
option(AUDIO_TOOLKIT_BUILD_BENCHMARKS "Build native benchmarks" OFF)

add_library(audio_toolkit_core
    src/core/audio_buffer.cpp
    src/core/audio_format.cpp
    src/core/audio_processor.cpp
    src/core/effect_registry.cpp
    src/core/gain_processor.cpp
    src/core/processing_pipeline.cpp
)
target_include_directories(audio_toolkit_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_features(audio_toolkit_core PUBLIC cxx_std_20)

find_path(MINIAUDIO_INCLUDE_DIRS NAMES miniaudio.h)
if(NOT MINIAUDIO_INCLUDE_DIRS)
    message(FATAL_ERROR "miniaudio.h not found; configure with the vcpkg toolchain")
endif()
find_package(Threads REQUIRED)

add_library(audio_toolkit_io STATIC
    src/core/io/capture_queue.cpp
    src/core/io/capture_source.cpp
    src/core/io/microphone.cpp
    src/core/io/miniaudio_decoder.cpp
    src/core/io/miniaudio_impl.c
    src/core/io/wav_reader.cpp
    src/core/io/wav_writer.cpp
)
target_include_directories(audio_toolkit_io SYSTEM PRIVATE "${MINIAUDIO_INCLUDE_DIRS}")
target_link_libraries(audio_toolkit_io
    PUBLIC audio_toolkit_core
    PRIVATE Threads::Threads ${CMAKE_DL_LIBS}
)
if(UNIX AND NOT APPLE)
    target_link_libraries(audio_toolkit_io PRIVATE m)
endif()
if(APPLE)
    target_link_libraries(audio_toolkit_io PRIVATE "-framework CoreFoundation" "-framework CoreAudio" "-framework AudioToolbox")
endif()

if(AUDIO_TOOLKIT_BUILD_EXAMPLES)
    add_executable(metadata_formats examples/metadata_formats.cpp)
    set_target_properties(metadata_formats PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(metadata_formats PRIVATE audio_toolkit_core)

    add_executable(audio_buffer_demo examples/audio_buffer_demo.cpp)
    set_target_properties(audio_buffer_demo PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(audio_buffer_demo PRIVATE audio_toolkit_core)

    add_executable(processor_lifecycle examples/processor_lifecycle.cpp)
    set_target_properties(processor_lifecycle PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(processor_lifecycle PRIVATE audio_toolkit_core)

    add_executable(io_adapter_demo examples/io_adapter_demo.cpp)
    set_target_properties(io_adapter_demo PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(io_adapter_demo PRIVATE audio_toolkit_io)

    add_executable(read_wav examples/read_wav.cpp)
    set_target_properties(read_wav PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(read_wav PRIVATE audio_toolkit_io)

    add_executable(write_wav examples/write_wav.cpp)
    set_target_properties(write_wav PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(write_wav PRIVATE audio_toolkit_io)

    add_executable(pipeline_demo examples/pipeline_demo.cpp)
    set_target_properties(pipeline_demo PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(pipeline_demo PRIVATE audio_toolkit_io)

    add_executable(apply_gain examples/apply_gain.cpp)
    set_target_properties(apply_gain PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(apply_gain PRIVATE audio_toolkit_io)

    add_executable(effect_discovery examples/effect_discovery.cpp)
    set_target_properties(effect_discovery PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(effect_discovery PRIVATE audio_toolkit_core)

    add_executable(capture_audio examples/capture_audio.cpp)
    set_target_properties(capture_audio PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(capture_audio PRIVATE audio_toolkit_io)

    add_executable(full_processing_flow examples/full_processing_flow.cpp)
    set_target_properties(full_processing_flow PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/examples"
    )
    target_link_libraries(full_processing_flow PRIVATE audio_toolkit_io)
endif()

if(AUDIO_TOOLKIT_BUILD_BENCHMARKS)
    add_executable(audio_toolkit_benchmarks benchmarks/pipeline_benchmark.cpp)
    set_target_properties(audio_toolkit_benchmarks PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/benchmarks"
    )
    target_compile_definitions(audio_toolkit_benchmarks PRIVATE AUDIO_TOOLKIT_BUILD_CONFIG="$<CONFIG>")
    target_link_libraries(audio_toolkit_benchmarks PRIVATE audio_toolkit_io)
    if(WIN32)
        target_link_libraries(audio_toolkit_benchmarks PRIVATE psapi)
    endif()
endif()

if(AUDIO_TOOLKIT_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_executable(audio_toolkit_tests
        tests/core/audio_buffer_test.cpp
        tests/core/audio_processor_test.cpp
        tests/core/capture_queue_test.cpp
        tests/core/capture_source_test.cpp
        tests/core/effect_registry_test.cpp
        tests/core/gain_processor_test.cpp
        tests/core/full_processing_flow_test.cpp
        tests/core/processing_pipeline_test.cpp
        tests/core/io_adapter_test.cpp
        tests/core/wav_reader_test.cpp
        tests/core/wav_writer_test.cpp
        tests/core/language_standard_test.cpp
        tests/core/audio_format_test.cpp
    )
    target_link_libraries(audio_toolkit_tests PRIVATE audio_toolkit_io GTest::gtest_main Threads::Threads)
    target_compile_features(audio_toolkit_tests PRIVATE cxx_std_20)

    include(GoogleTest)
    gtest_discover_tests(audio_toolkit_tests)
    add_test(NAME MiniaudioImplementationDefinedOnce
        COMMAND "${CMAKE_COMMAND}" -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckMiniaudioImplementation.cmake"
    )

    add_custom_target(check_test_discovery ALL
        COMMAND "${CMAKE_COMMAND}"
            -DTEST_EXECUTABLE=$<TARGET_FILE:audio_toolkit_tests>
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckTestDiscovery.cmake"
        DEPENDS audio_toolkit_tests
        VERBATIM
    )
endif()
