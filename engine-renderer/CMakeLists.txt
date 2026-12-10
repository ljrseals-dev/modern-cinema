add_library(engine-renderer STATIC src/renderer.cpp)
target_include_directories(engine-renderer PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-renderer PUBLIC engine-rhi engine-ecs engine_options)
engine_set_strict_warnings(engine-renderer)
engine_enable_sanitizers(engine-renderer)
add_library(Engine::Renderer ALIAS engine-renderer)
