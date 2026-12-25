cmake_minimum_required(VERSION 3.24)
project(PAQ6Next VERSION 0.1.0 LANGUAGES CXX)

option(PAQ6NEXT_BUILD_TESTS "Build PAQ6-Next tests" ON)

add_library(paq6next_core src/core/version.cpp)
target_include_directories(paq6next_core PUBLIC $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>)
target_compile_features(paq6next_core PUBLIC cxx_std_20)

if(MSVC)
    target_compile_options(paq6next_core PRIVATE /W4 /permissive- /EHsc)
else()
    target_compile_options(paq6next_core PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(paq6next src/cli/main.cpp)
target_link_libraries(paq6next PRIVATE paq6next_core)

if(PAQ6NEXT_BUILD_TESTS)
    enable_testing()
    add_executable(paq6next_smoke_test tests/smoke_test.cpp)
    target_link_libraries(paq6next_smoke_test PRIVATE paq6next_core)
    add_test(NAME smoke COMMAND paq6next_smoke_test)
endif()
