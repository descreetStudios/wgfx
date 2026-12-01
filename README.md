<div align="center">

# wgfx

**A C++20 Vulkan renderer for modern projects.**

<a href="https://isocpp.org/"><img src="https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white" alt="C++20"></a>
<a href="https://cmake.org/"><img src="https://img.shields.io/badge/CMake-3.25%2B-064F8C?logo=cmake&logoColor=white" alt="CMake 3.25+"></a>
<a href="https://www.vulkan.org/"><img src="https://img.shields.io/badge/Vulkan-1.3%2B-AC162C?logo=vulkan&logoColor=white" alt="Vulkan 1.3+"></a>

</div>

`wgfx` is a Vulkan renderer for C++ projects.
It builds on `wcore` and wraps Vulkan behind a clean C++20 API.

## Requirements

- CMake 3.25 or newer
- A compiler with C++20 support
- Vulkan SDK 1.3 or newer (`find_package(Vulkan)` must succeed)
- Network access on the first configure (Catch2, `wcore` and VMA are fetched by CMake)

On macOS, install the Xcode Command Line Tools (for the Cocoa and QuartzCore
frameworks) and a Vulkan SDK that ships MoltenVK. Surfaces are created with
`VK_EXT_metal_surface`; `NativeWindow::window` must hold a `CAMetalLayer*`.

## Get the source

```sh
git clone https://github.com/descreetStudios/wgfx.git
cd wgfx
```

## Build

The project ships with CMake presets for Windows, Linux, and macOS, covering
the common compilers and the `Debug`, `Release`, and `RelWithDebInfo` (`reldeb`)
configurations. Each preset configures into its own directory,
`build/<preset-name>`.

List the presets available on your platform:

```sh
cmake --list-presets
```

Then configure and build:

```sh
# Windows / MSVC
cmake --preset windows-msvc-debug
cmake --build --preset windows-msvc-debug

# Linux / GCC
cmake --preset linux-gcc-debug
cmake --build --preset linux-gcc-debug

# macOS / Clang
cmake --preset macos-clang-debug
cmake --build --preset macos-clang-debug
```

Replace `debug` with `release` or `reldeb`, and the compiler prefix with one
of the supported toolchains:

| Platform | Presets |
| --- | --- |
| Windows | `windows-msvc-*`, `windows-clang-*`, `windows-mingw-*` |
| Linux | `linux-gcc-*`, `linux-clang-*` |
| macOS | `macos-clang-*` |

The presets use the Ninja generator, so `ninja` and the selected compiler
must be on `PATH`. On Windows, run from a **Developer PowerShell** or **x64
Native Tools Command Prompt for Visual Studio** so that `cl` and the bundled
`ninja.exe` are available; the Clang and MinGW presets require those
toolchains to be installed. On macOS, the Xcode Command Line Tools provide
`clang++`, Ninja, and the Cocoa/QuartzCore frameworks. The Vulkan SDK must
also be installed on every platform so that `find_package(Vulkan)` succeeds.

Or configure manually:

```sh
cmake -S . -B build
cmake --build build
```

Use `-DCMAKE_BUILD_TYPE=Release` with single-config generators (Ninja,
Makefiles) and `--config Release` with multi-config generators (Visual
Studio).

### Build options

| Option | Default | Description |
| --- | --- | --- |
| `WGFX_BUILD_TESTS` | `ON` when top-level | Build the test suite |
| `WGFX_BUILD_SANDBOX` | `ON` when top-level | Build the sandbox |

When `wgfx` is added as a subdirectory of another project, tests and the sandbox default to `OFF`, so the parent build is not affected. If a sibling `wcore` checkout is not present, it is fetched from GitHub.

## Run the tests

```sh
ctest --test-dir build/windows-msvc-debug --output-on-failure
```

Use the directory of the preset you built. With a multi-config generator, add
`-C <Config>`.

The tests use [Catch2](https://github.com/catchorg/Catch2) v3, fetched automatically at configure time. Test discovery is registered with CTest, so each `TEST_CASE` runs as an individual test. The suite covers the version header, public types, swapchain selection helpers, and Vulkan runtime behaviour (instance, device, surface, swapchain and presentation), including a real-window render/resize test on Windows.

## Run the sandbox

```sh
cmake --build --preset windows-msvc-debug --target wgfx_sandbox
./build/windows-msvc-debug/sandbox/wgfx_sandbox.exe
```

## Use it in your project

### As a subdirectory

```cmake
add_subdirectory(third_party/wgfx)

target_link_libraries(my_app PRIVATE wgfx::wgfx)
```

### With FetchContent

```cmake
include(FetchContent)

FetchContent_Declare(wgfx
	GIT_REPOSITORY https://github.com/descreetStudios/wgfx.git
	GIT_TAG v1.0.0
)
FetchContent_MakeAvailable(wgfx)

target_link_libraries(my_app PRIVATE wgfx::wgfx)
```

In both cases the include directories and Vulkan dependency come from the target. Include public headers by their path under `<wgfx/...>`.

Public headers are opt-in: include only the modules you use. The roadmap is expected to grow, but the package name, target name, `Renderer` facade, and header layout are intended to remain stable.
