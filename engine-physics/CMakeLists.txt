add_library(engine-physics STATIC src/physics.cpp)
target_include_directories(engine-physics PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-physics PUBLIC engine-core engine-ecs engine_options)
engine_set_strict_warnings(engine-physics)
engine_enable_sanitizers(engine-physics)
add_library(Engine::Physics ALIAS engine-physics)
