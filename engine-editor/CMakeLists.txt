add_library(engine-editor STATIC src/editor.cpp)
target_include_directories(engine-editor PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-editor PUBLIC engine-renderer engine-ecs engine_options)
engine_set_strict_warnings(engine-editor)
engine_enable_sanitizers(engine-editor)
add_library(Engine::Editor ALIAS engine-editor)
