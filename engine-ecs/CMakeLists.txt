add_library(engine-ecs STATIC
    src/registry.cpp
    src/transform.cpp
)

target_include_directories(engine-ecs
    PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:include>
)

target_link_libraries(engine-ecs PUBLIC engine-core engine_options)
engine_set_strict_warnings(engine-ecs)
engine_enable_sanitizers(engine-ecs)

add_library(Engine::Ecs ALIAS engine-ecs)
