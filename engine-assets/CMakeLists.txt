add_library(engine-assets STATIC src/assets.cpp)
target_include_directories(engine-assets PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-assets PUBLIC engine-core engine_options)
engine_set_strict_warnings(engine-assets)
engine_enable_sanitizers(engine-assets)
add_library(Engine::Assets ALIAS engine-assets)
