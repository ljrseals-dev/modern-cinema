cmake_minimum_required(VERSION 3.20)
project(EngineWorkspace VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Options
option(ENGINE_ENABLE_ASAN  "Enable AddressSanitizer" OFF)
option(ENGINE_ENABLE_UBSAN "Enable UndefinedBehaviorSanitizer" OFF)
option(ENGINE_ENABLE_TSAN  "Enable ThreadSanitizer" OFF)
option(ENGINE_BUILD_TESTS  "Build unit tests" ON)
option(ENGINE_BUILD_SAMPLES "Build samples" ON)

list(APPEND CMAKE_MODULE_PATH "${CMAKE_CURRENT_SOURCE_DIR}/cmake")
include(CompilerWarnings)
include(Sanitizers)
include(EngineOptions)

# Core modules
add_subdirectory(engine-core)
add_subdirectory(engine-ecs)
add_subdirectory(engine-rhi)
add_subdirectory(engine-renderer)
add_subdirectory(engine-physics)
add_subdirectory(engine-assets)
add_subdirectory(engine-editor)
add_subdirectory(engine-sprites)
add_subdirectory(engine-cinema)
add_subdirectory(engine-mcp)

if(ENGINE_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

if(ENGINE_BUILD_SAMPLES)
    add_subdirectory(samples)
endif()

# Summary
message(STATUS "EngineWorkspace ${PROJECT_VERSION}")
message(STATUS "  C++ standard : ${CMAKE_CXX_STANDARD}")
message(STATUS "  ASan         : ${ENGINE_ENABLE_ASAN}")
message(STATUS "  UBSan        : ${ENGINE_ENABLE_UBSAN}")
message(STATUS "  Tests        : ${ENGINE_BUILD_TESTS}")
