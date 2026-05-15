cmake_minimum_required(VERSION 3.25)

project(neural_knowledge
    VERSION 0.1.0
    DESCRIPTION "Spatial, unsupervised, graph-isomorphism neural network simulator"
    LANGUAGES CXX
)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(ProjectOptions)

option(NK_BUILD_TESTS "Build unit tests" ON)
option(NK_BUILD_APP   "Build the GUI application" ON)

add_library(nk_public_headers INTERFACE)
target_include_directories(nk_public_headers INTERFACE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_features(nk_public_headers INTERFACE cxx_std_20)

add_subdirectory(src/core)
add_subdirectory(src/io)

if(NK_BUILD_APP)
    add_subdirectory(src/viz)
    add_subdirectory(src/app)
endif()

if(NK_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()
