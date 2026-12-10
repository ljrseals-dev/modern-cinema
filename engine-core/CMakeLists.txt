add_library(engine-core STATIC
    src/math.cpp
    src/allocator.cpp
    src/job_system.cpp
    src/clock.cpp
)

target_include_directories(engine-core
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(engine-core PUBLIC engine_options)
engine_set_strict_warnings(engine-core)
engine_enable_sanitizers(engine-core)

# Optional: expose as alias
add_library(Engine::Core ALIAS engine-core)
