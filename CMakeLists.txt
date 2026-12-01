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
target_compile_options(tinycol_lib PRIVATE -Wall -Wextra -Wpedantic)

add_executable(tinycol apps/main.cpp)
target_link_libraries(tinycol PRIVATE tinycol_lib)

add_executable(bench_count bench/bench_count.cpp)
target_link_libraries(bench_count PRIVATE tinycol_lib)

add_executable(bench_storage bench/bench_storage.cpp)
target_link_libraries(bench_storage PRIVATE tinycol_lib)