add_library(engine-cinema STATIC src/cinema.cpp)
target_include_directories(engine-cinema PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-cinema PUBLIC engine-core engine-sprites engine_options)
engine_set_strict_warnings(engine-cinema)
engine_enable_sanitizers(engine-cinema)
add_library(Engine::Cinema ALIAS engine-cinema)
