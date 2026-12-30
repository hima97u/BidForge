cmake_minimum_required(VERSION 3.20)

project(BidForge VERSION 0.1.0 LANGUAGES CXX)

include(CTest)
include(FetchContent)

add_library(BidForgeCore
    src/BidForge.cpp
)

target_include_directories(BidForgeCore PUBLIC include)
target_compile_features(BidForgeCore PUBLIC cxx_std_17)
set_target_properties(BidForgeCore PROPERTIES CXX_EXTENSIONS OFF)

add_executable(BidForge
    src/main.cpp
)

target_link_libraries(BidForge PRIVATE BidForgeCore)
target_compile_features(BidForge PRIVATE cxx_std_17)
set_target_properties(BidForge PROPERTIES CXX_EXTENSIONS OFF)

add_executable(BidForgeBench
    bench/benchmark.cpp
)
target_link_libraries(BidForgeBench PRIVATE BidForgeCore)
target_compile_features(BidForgeBench PRIVATE cxx_std_17)
set_target_properties(BidForgeBench PROPERTIES CXX_EXTENSIONS OFF)

if(BUILD_TESTING)
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.14.0.zip
    )
    FetchContent_MakeAvailable(googletest)

    add_executable(BidForgeTests
        tests/BidForgeTests.cpp
    )
    target_link_libraries(BidForgeTests PRIVATE BidForgeCore GTest::gtest_main)
    target_compile_features(BidForgeTests PRIVATE cxx_std_17)
    set_target_properties(BidForgeTests PROPERTIES CXX_EXTENSIONS OFF)

    include(GoogleTest)
    gtest_discover_tests(BidForgeTests)
endif()
