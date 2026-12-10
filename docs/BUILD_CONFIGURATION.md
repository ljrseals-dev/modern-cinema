# Build configuration

The supported CMake presets are:

- `debug`: Debug build with tests and headless sample enabled.
- `debug-sanitized`: Debug with AddressSanitizer and UndefinedBehaviorSanitizer.
- `release`: optimized Release build with tests and headless sample enabled.

For each preset, run configure, build, and test:

```sh
cmake --preset debug
cmake --build --preset debug --parallel
ctest --preset debug
```

Repeat with `debug-sanitized` and `release` as the preset name. The engine-build
workflow executes all three configurations for pushes to main/feature branches
and pull requests targeting main.

A successful configure is not proof that all modules are implemented. Module
sources must exist in the repository and be compiled by their module CMakeLists;
tests must exercise those modules.