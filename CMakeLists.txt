cmake_minimum_required(VERSION 3.12)

project(audio_toolkit LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

option(AUDIO_TOOLKIT_BUILD_TESTS "Build native tests" OFF)
option(AUDIO_TOOLKIT_BUILD_EXAMPLES "Build native examples" OFF)

add_library(audio_toolkit_core
    src/core/audio_buffer.cpp
    src/core/audio_format.cpp
)
target_include_directories(audio_toolkit_core PUBLIC
    "${CMAKE_CURRENT_SOURCE_DIR}/src"
)
target_compile_features(audio_toolkit_core PUBLIC cxx_std_20)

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
endif()

if(AUDIO_TOOLKIT_BUILD_TESTS)
    enable_testing()
    find_package(GTest CONFIG REQUIRED)

    add_executable(audio_toolkit_tests
        tests/core/audio_buffer_test.cpp
        tests/core/language_standard_test.cpp
        tests/core/audio_format_test.cpp
    )
    target_link_libraries(audio_toolkit_tests PRIVATE audio_toolkit_core GTest::gtest_main)
    target_compile_features(audio_toolkit_tests PRIVATE cxx_std_20)

    include(GoogleTest)
    gtest_discover_tests(audio_toolkit_tests)

    add_custom_target(check_test_discovery ALL
        COMMAND "${CMAKE_COMMAND}"
            -DTEST_EXECUTABLE=$<TARGET_FILE:audio_toolkit_tests>
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/CheckTestDiscovery.cmake"
        DEPENDS audio_toolkit_tests
        VERBATIM
    )
endif()
