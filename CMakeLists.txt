cmake_minimum_required(VERSION 3.20)
project(tinycol LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(tinycol_lib
    src/csv_reader.cpp
    src/dictionary.cpp
    src/query.cpp
    src/storage.cpp
    src/bitpack.cpp
)

target_include_directories(tinycol_lib PUBLIC include)
# Warning flags shared by all targets
add_library(tinycol_warnings INTERFACE)
target_compile_options(tinycol_warnings INTERFACE -Wall -Wextra -Wpedantic)
target_link_libraries(tinycol_lib PRIVATE tinycol_warnings)

add_executable(tinycol apps/main.cpp)
target_link_libraries(tinycol PRIVATE tinycol_lib tinycol_warnings)

add_executable(bench_count bench/bench_count.cpp)
target_link_libraries(bench_count PRIVATE tinycol_lib tinycol_warnings)

add_executable(bench_storage bench/bench_storage.cpp)
target_link_libraries(bench_storage PRIVATE tinycol_lib tinycol_warnings)

# ---------- Unit tests ----------
option(TINYCOL_BUILD_TESTS "Build unit tests" ON)

if(TINYCOL_BUILD_TESTS)
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.17.0.zip
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    )
    FetchContent_MakeAvailable(googletest)

    enable_testing()
    add_executable(tinycol_tests
        tests/test_bitpack.cpp
        tests/test_csv.cpp
        tests/test_dictionary.cpp
        tests/test_table.cpp
    )
    target_link_libraries(tinycol_tests PRIVATE tinycol_lib GTest::gtest_main tinycol_warnings)
    target_compile_definitions(tinycol_tests PRIVATE
        TINYCOL_TEST_DATA="${CMAKE_SOURCE_DIR}/tests/data"
    )

    include(GoogleTest)
    gtest_discover_tests(tinycol_tests)
endif()