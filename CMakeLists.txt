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

include(CTest)
if(BUILD_TESTING)
    add_executable(cache_tests tests/cache_tests.cpp src/cache.cpp src/workload.cpp)
    target_include_directories(cache_tests PRIVATE include)
    add_test(NAME cache_tests COMMAND cache_tests)
endif()
