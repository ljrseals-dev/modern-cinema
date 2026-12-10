add_library(engine-sprites STATIC src/sprite.cpp)
target_include_directories(engine-sprites PUBLIC
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)
target_link_libraries(engine-sprites PUBLIC engine_options)
engine_set_strict_warnings(engine-sprites)
engine_enable_sanitizers(engine-sprites)
add_library(Engine::Sprites ALIAS engine-sprites)
