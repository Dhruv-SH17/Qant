cmake_minimum_required(VERSION 3.25...4.4)

project(qant_engine
    VERSION 0.1.0
    DESCRIPTION "C++ backtesting engine for Qant"
    LANGUAGES CXX
)

option(QANT_BUILD_TESTS "Build the C++ unit tests" ON)

# Warning flags, shared by every target that links this.
add_library(qant_warnings INTERFACE)
if(MSVC)
    target_compile_options(qant_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(qant_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# The engine library.
add_library(qant_core STATIC
    src/metrics.cpp
)
add_library(qant::core ALIAS qant_core)

target_sources(qant_core PUBLIC
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include
    FILES
        include/qant/metrics.h
        include/qant/trade.h
        include/qant/types.h
        include/qant/portfolio.h
)

target_include_directories(qant_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)
target_compile_features(qant_core PUBLIC cxx_std_20)
set_target_properties(qant_core PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(qant_core PRIVATE qant_warnings)

# Unit tests.
if(QANT_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        Catch2
        GIT_REPOSITORY https://github.com/catchorg/Catch2.git
        GIT_TAG        v3.16.1
        GIT_SHALLOW    TRUE
    )
    FetchContent_MakeAvailable(Catch2)

    add_executable(qant_tests
        tests/test_metrics.cpp
    )
    set_target_properties(qant_tests PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(qant_tests PRIVATE qant::core qant_warnings Catch2::Catch2WithMain)

    enable_testing()
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)
    catch_discover_tests(qant_tests)
endif()