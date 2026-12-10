add_library(engine-rhi STATIC src/rhi.cpp)
target_include_directories(engine-rhi PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-rhi PUBLIC engine-core engine_options)
engine_set_strict_warnings(engine-rhi)
engine_enable_sanitizers(engine-rhi)
add_library(Engine::Rhi ALIAS engine-rhi)
