cmake_minimum_required(VERSION 3.25...4.4)

project(qant_engine
    VERSION 0.1.0
    DESCRIPTION "C++ backtesting engine for Qant"
    LANGUAGES CXX
)

option(QANT_BUILD_TESTS "Build the C++ unit tests" ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)

# Warning flags, shared by every target that links this.
add_library(qant_warnings INTERFACE)
if(MSVC)
    target_compile_options(qant_warnings INTERFACE /W4 /permissive-)
else()
    target_compile_options(qant_warnings INTERFACE -Wall -Wextra -Wpedantic)
endif()

# The engine library.
add_library(qant_engine STATIC
    src/metrics.cpp
    src/portfolio.cpp
    src/tableView.cpp
    src/backtestConfig.cpp
    src/backtester.cpp
    src/profiler.cpp
)
add_library(qant::engine ALIAS qant_engine)

target_sources(qant_engine PUBLIC
    FILE_SET HEADERS
    BASE_DIRS ${CMAKE_CURRENT_SOURCE_DIR}/include
    FILES
        include/qant/metrics.h
        include/qant/trade.h
        include/qant/types.h
        include/qant/constants.h
        include/qant/portfolio.h
        include/qant/tableView.h
        include/qant/backtestConfig.h
        include/qant/backtester.h
        include/qant/profiler.h
)

target_compile_features(qant_engine PUBLIC cxx_std_20)
set_target_properties(qant_engine PROPERTIES CXX_EXTENSIONS OFF)
target_link_libraries(qant_engine PRIVATE qant_warnings)

if(SKBUILD)
    find_package(Python COMPONENTS Interpreter Development.Module REQUIRED)
    find_package(pybind11 CONFIG REQUIRED)
    pybind11_add_module(_engine bindings/module.cpp)
    target_link_libraries(_engine PRIVATE qant::engine)
    install(TARGETS _engine DESTINATION qant)
endif()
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
        tests/test_portfolio.cpp
        tests/test_backtester.cpp
        tests/test_backtestConfig.cpp
        tests/test_run.cpp
        tests/test_metrics.cpp
        tests/test_tableView.cpp
    )
    set_target_properties(qant_tests PROPERTIES CXX_EXTENSIONS OFF)
    target_link_libraries(qant_tests PRIVATE qant::engine qant_warnings Catch2::Catch2WithMain)

    enable_testing()
    list(APPEND CMAKE_MODULE_PATH ${catch2_SOURCE_DIR}/extras)
    include(Catch)
    catch_discover_tests(qant_tests)
endif()