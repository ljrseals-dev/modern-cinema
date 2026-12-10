add_executable(engine_smoke engine_smoke.cpp)
target_link_libraries(engine_smoke PRIVATE engine-renderer engine_options)
engine_set_strict_warnings(engine_smoke)
engine_enable_sanitizers(engine_smoke)

# Deterministic integration scene exercises ECS, transforms, physics, render graph,
# editor profiling, and Null RHI submission in one executable.
add_executable(engine_scene_integration scene_integration.cpp)
target_link_libraries(engine_scene_integration PRIVATE
    engine-editor engine-physics engine-renderer engine_options
)
engine_set_strict_warnings(engine_scene_integration)
engine_enable_sanitizers(engine_scene_integration)

if(ENGINE_BUILD_TESTS)
    add_test(NAME engine_scene_integration COMMAND engine_scene_integration)
endif()

# Modern Cinema nine-stage scene; writes cinema_NN_<stage>.ppm to its argument directory.
add_executable(engine_cinema_scene cinema_scene.cpp)
target_link_libraries(engine_cinema_scene PRIVATE engine-cinema engine_options)
engine_set_strict_warnings(engine_cinema_scene)
engine_enable_sanitizers(engine_cinema_scene)

if(ENGINE_BUILD_TESTS)
    add_test(NAME engine_cinema_scene
             COMMAND engine_cinema_scene ${CMAKE_CURRENT_BINARY_DIR})
endif()

# stdio MCP server exposing the Modern Cinema toolset (see docs/MCP.md).
add_executable(engine_mcp_server mcp_server.cpp)
target_link_libraries(engine_mcp_server PRIVATE engine-mcp engine_options)
engine_set_strict_warnings(engine_mcp_server)
engine_enable_sanitizers(engine_mcp_server)
