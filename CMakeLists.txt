cmake_minimum_required(VERSION 3.16)
project(adaptive_cache_engine LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(adaptive_cache
    src/main.cpp
    src/cache.cpp
    src/workload.cpp
)
target_include_directories(adaptive_cache PRIVATE include)