# Common interface library that every engine module links against
add_library(engine_options INTERFACE)
target_compile_features(engine_options INTERFACE cxx_std_20)

if(MSVC)
    target_compile_definitions(engine_options INTERFACE
        _CRT_SECURE_NO_WARNINGS
        NOMINMAX
        WIN32_LEAN_AND_MEAN
    )
endif()

# Platform detection
if(WIN32)
    target_compile_definitions(engine_options INTERFACE ENGINE_PLATFORM_WINDOWS=1)
elseif(APPLE)
    target_compile_definitions(engine_options INTERFACE ENGINE_PLATFORM_APPLE=1)
elseif(UNIX)
    target_compile_definitions(engine_options INTERFACE ENGINE_PLATFORM_LINUX=1)
endif()
