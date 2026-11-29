cmake_minimum_required(VERSION 3.25)
project(wgfx VERSION 1.0.0 LANGUAGES CXX)

# Options
option(WGFX_BUILD_TESTS "Build wgfx tests" ${PROJECT_IS_TOP_LEVEL})
option(WGFX_BUILD_SANDBOX "Build wgfx sandbox" ${PROJECT_IS_TOP_LEVEL})

if(PROJECT_IS_TOP_LEVEL)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
endif()

# Dependencies
include(cmake/dependencies.cmake)

# Library
add_library(wgfx STATIC)
add_library(wgfx::wgfx ALIAS wgfx)

target_sources(wgfx PRIVATE
    "src/version.cpp"
    "src/platform/surface.cpp"
    "src/renderer.cpp"
    "src/vulkan/common.cpp"
    "src/vulkan/instance.cpp"
    "src/vulkan/debug_messenger.cpp"
    "src/vulkan/context.cpp"
    "src/vulkan/surface.cpp"
    "src/vulkan/physical_device.cpp"
    "src/vulkan/device.cpp"
)

# Version
configure_file(
    cmake/version.hpp.in
    ${CMAKE_CURRENT_BINARY_DIR}/include/wgfx/version.generated.hpp
    @ONLY)

# Target
target_include_directories(wgfx
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_BINARY_DIR}/include
    PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(wgfx
    PUBLIC
        wcore::wcore
        glm::glm
    PRIVATE
        Vulkan::Vulkan
        VulkanMemoryAllocator
)

target_compile_definitions(wgfx PUBLIC
    GLM_FORCE_DEPTH_ZERO_TO_ONE
    $<$<CONFIG:Debug>:WGFX_DEBUG=1>)

if(WIN32)
    target_compile_definitions(wgfx PRIVATE
        VK_USE_PLATFORM_WIN32_KHR)
    add_compile_definitions(NOMINMAX)
elseif(UNIX AND NOT APPLE)
    find_package(X11)
    find_package(Wayland)

    set(WGFX_VULKAN_PLATFORM_DEFS "")
    set(WGFX_WINDOW_PLATFORM_DEFS "")

    if(X11_FOUND)
        list(APPEND WGFX_VULKAN_PLATFORM_DEFS
            VK_USE_PLATFORM_XLIB_KHR)
        list(APPEND WGFX_WINDOW_PLATFORM_DEFS
            WGFX_USE_X11=1)
    endif()
    if(Wayland_FOUND)
        list(APPEND WGFX_VULKAN_PLATFORM_DEFS
            VK_USE_PLATFORM_WAYLAND_KHR)
        list(APPEND WGFX_WINDOW_PLATFORM_DEFS
            WGFX_USE_WAYLAND=1)
    endif()

    if(NOT WGFX_VULKAN_PLATFORM_DEFS)
        message(FATAL_ERROR
            "Linux Vulkan surface support requires X11 or Wayland development headers")
    endif()

    target_compile_definitions(wgfx PRIVATE
        ${WGFX_VULKAN_PLATFORM_DEFS})
endif()

target_compile_features(wgfx PUBLIC cxx_std_20)

target_compile_options(wgfx PRIVATE
    $<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
    $<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>
)

# For Linux/macOS shared modules
set_target_properties(wgfx
    PROPERTIES POSITION_INDEPENDENT_CODE ON)

# Tests
if(WGFX_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()

# Sandbox
if(WGFX_BUILD_SANDBOX)
    add_subdirectory(sandbox)
endif()
