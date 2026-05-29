# Agent instructions

Read this file before generating or editing anything in this project.

## Rules

1. **No comments** — Do not write comments in code unless the logic is genuinely hard to follow without them.

2. **One module per feature** — Every new functionality gets its own files:
   - Prefer a `.hpp` header + `.cpp` source (e.g. `wifi.hpp` / `wifi.cpp`).
   - Use a header-only `.hpp` only when there is no separate implementation to compile.
   - Register new sources in `ESP/main/CMakeLists.txt`.

3. **C++ and style** — Write C++, not C. Follow the [C++ Core Guidelines](https://isocpp.github.io/CppCoreGuidelines/CppCoreGuidelines) for design and safety, and the [Google C++ Style Guide](https://google.github.io/styleguide/cppguide.html) for naming and layout:
   - Headers: `.hpp` with `#pragma once`
   - Sources: `.cpp`
   - Types: `PascalCase`; functions/variables: `snake_case`; constants: `kPascalCase` or `constexpr` in a namespace
   - Keep modules small, use RAII, prefer `constexpr` and explicit types over macros
   - ESP-IDF C APIs stay in `.cpp` files; expose a thin C++ interface from the header

4. **No dynamic memory in application code** — Our firmware must not allocate from the heap in code we write:
   - No `new`, `delete`, `malloc`, `free`, or STL containers that allocate (`std::vector`, `std::string`, etc.)
   - No returning large structs by value on hot paths when a reference/out-parameter avoids stack pressure
   - Prefer **static storage** (`static` file-scope buffers, fixed-size arrays) or **stack buffers with known max size**
   - Use **FreeRTOS static APIs** where we create tasks, timers, or event groups (`xTaskCreateStatic`, `xTimerCreateStatic`, `xEventGroupCreateStatic`)
   - ESP-IDF / lwIP may still allocate internally (WiFi, sockets); keep our call stacks generous and avoid deep nesting in socket paths
   - Build flags: `-fno-exceptions -fno-rtti` (already set in `ESP/main/CMakeLists.txt`)

5. **ETL instead of STL** — Use the [Embedded Template Library](https://www.etlcpp.com/) for fixed-size C++ containers:
   - Component: `ESP/components/etl/` (header-only); `REQUIRES etl` in `CMakeLists.txt`
   - Profile: `ESP/main/etl_profile.h` (`ETL_NO_STL`, `ETL_NO_EXCEPTIONS`)
   - Use `etl::array`, `etl::span`, etc. — never `std::array` / `std::vector` in new code
   - `<cstring>` (`memcpy`, `memset`) is fine for raw bytes; avoid `<algorithm>` / iostreams unless ETL provides an equivalent

6. **Secrets** — WiFi credentials live in `ESP/main/wifi_pass.h` (gitignored). Commit only `wifi_pass.h.example`; never put SSIDs or passwords in tracked files.

## Project layout

```
ESP/main/          firmware modules (main.cpp, wifi, dsu_manager, sensors, …)
ESP/components/etl/  ETL headers
src/               Python DSU reference / test tools
```

Firmware target: **ESP32-C3**, ESP-IDF v6, project root `ESP/`.
