# libavm-retom

[![pipeline status](https://git.avmenergo.ru/avm-energo/libavm-retom/badges/master/pipeline.svg)](https://git.avmenergo.ru/avm-energo/libavm-retom/-/pipelines)
[![latest release](https://git.avmenergo.ru/avm-energo/libavm-retom/-/badges/release.svg)](https://git.avmenergo.ru/avm-energo/libavm-retom/-/releases)

Русская версия: [README_RU.md](README_RU.md)

**libavm-retom** is a driver library for **РЕТОМ-51** (RETOM-51) relay test-bench devices made by NPP Dinamika (<https://dynamics.com.ru/>), for AVM-Energo projects. Its GUI client is [avm-retom](https://git.avmenergo.ru/avm-energo/avm-retom).

This software was made by AVM-Energo LLC with the help of Claude.

The library talks to the device over its FTDI virtual COM port (`QSerialPort`, VID/PID `0403:6001`).

The API surface implements: `connect`/`disconnect`, `enable`/`disable`, `apply`/`off`/`safetyStop`, `readInputContacts`, `setOutContact`.

## Requirements

- CMake 3.25+ and Ninja.
- C++17 compiler. Linux toolchains in `cmake/arch` use `clang` / `clang++` with the target triple; cross builds for `arm64` and `armhf` also need the corresponding GNU cross sysroot and Qt 6 development packages for that architecture (e.g. `g++-aarch64-linux-gnu`, `g++-arm-linux-gnueabihf`, `qt6-base-dev:arm64`, `qt6-serialport-dev:arm64`, `qt6-serialport-dev:armhf`).
- Qt 6 (`Core`, `SerialPort`, plus `Test` for unit tests).
- For `amd64-mingw64` (Windows cross build): MinGW `x86_64-w64-mingw32-gcc`, `x86_64-w64-mingw32-g++`, `x86_64-w64-mingw32-windres`, cross-built Qt 6 for MinGW and native host Qt 6 tools under `/usr` (`QT_HOST_PATH`).
- Packaging tools: `dpkg-shlibdeps` (`dpkg-dev`) and `file` for DEB, `rpmbuild` for RPM, `gzip` for release changelogs.
- Development hooks (optional): `pre-commit`, `clang-format` and `cmakelang` (`cmake-format`, `cmake-lint`).

## Build and test

Standard CMake presets live in `CMakePresets.json`. `BUILD_SHARED_LIBS` defaults to `ON` in presets. At configure time `AVM_PROJECT_VERSION` (environment variable) overrides the project version in top-level builds.

| Preset | Purpose |
|---|---|
| `test` | Native Linux build with `clang` (`x86_64-linux-gnu`) and QtTest unit tests (`BUILD_TESTING=ON`). |
| `amd64-deb` | Debian/Ubuntu amd64 package build (`CMAKE_INSTALL_LIBDIR=lib/x86_64-linux-gnu`). |
| `arm64-deb` | Cross build for Debian arm64 (`lib/aarch64-linux-gnu`). |
| `armhf-deb` | Cross build for Debian armhf (`lib/arm-linux-gnueabihf`), Trixie and Bookworm. |
| `amd64-fc43` | Fedora 43 x86_64 build (`lib64`). |
| `amd64-mingw64` | Windows x86_64 cross build with MinGW. |

```bash
# configure -> build test targets -> ctest
cmake --workflow --preset test

# configure/build a preset manually
cmake --preset amd64-deb
cmake --build --preset amd64-deb
```

Cache options:
- `BUILD_SHARED_LIBS` (`ON`/`OFF`) — shared or static main library.
- `BUILD_TESTING` / `RETOM_BUILD_TESTS` — unit tests in `tests/` (built at top level when both are `ON`).
- `RETOM_BUILD_EXAMPLES` — examples in `examples/` (default `ON` at top level).
- `RETOM_BUILD_TOOLS` — live-hardware diagnostic tools in `tools/` (default `ON` at top level).
- `PROJECT_INSTALL_CMAKEDIR` — install directory for CMake package files (default `${CMAKE_INSTALL_LIBDIR}/cmake/libavm-retom`).

Standalone shared builds (`BUILD_SHARED_LIBS=ON`, top level) also build `${PROJECT_NAME}-static`, whose archive is `libavm-retom.a` on non-MSVC systems.

`tests/`, `examples/` and `tools/` are only configured when this repository is the top-level project, so `add_subdirectory()`/`FetchContent` consumers only build the library.

## Install and consumption

```bash
cmake --preset amd64-deb
cmake --build --preset amd64-deb
cmake --install build/amd64-deb --prefix /tmp/libavm-retom-prefix
```

Installed CMake package exports `libavm-retom::libavm-retom` (and `libavm-retom::libavm-retom-static` from a standalone shared build). `libavm-retomConfig.cmake` calls `find_dependency(Qt6 REQUIRED COMPONENTS Core SerialPort)`.

With `find_package`:

```cmake
find_package(libavm-retom CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE libavm-retom::libavm-retom)
```

With `add_subdirectory` / `FetchContent` link the target name directly (no `avm-energo::` alias is created):

```cmake
add_subdirectory(libavm-retom)
target_link_libraries(my_app PRIVATE libavm-retom)
```

## Usage

```cpp
#include <libavm-retom/driver.h>

retom::RetomConfig cfg;
retom::RetomDriver driver(cfg);  // real FtdiTransport, found by VID/PID

driver.connect(/* enable = */ true);

retom::RetomSignalSet sigSet;
sigSet.u["A"] = 1.0;   // Ua = 1.0 V
sigSet.freq = 50.0;
driver.apply(sigSet);

driver.off();
driver.disconnect();
```

If the test bench has more than one FTDI device attached, pass an explicit `FtdiTransport` with a COM port instead of relying on VID/PID lookup:

```cpp
retom::RetomDriver driver(cfg, std::make_unique<retom::FtdiTransport>(
    retom::kRetomVid, retom::kRetomPid, "COM10"));
```

Every call throws `retom::RetomError` (or one of its subclasses) on failure. See `tools/live_smoke_test.cpp` for a full hardware run — it requires a live RETOM-51 and bench safety agreement.
