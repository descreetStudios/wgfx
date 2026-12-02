include(FetchContent)

# Catch2
FetchContent_Declare(Catch2
	GIT_REPOSITORY https://github.com/catchorg/Catch2.git
	GIT_TAG v3.16.1
	GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

# Catch2 defaults to C++14 while the tests use C++20. Its std::string_view
# support (CATCH_CONFIG_CPP17_STRING_VIEW) is auto-detected from the language
# standard, so the library and the tests must agree. Without this, the test
# translation unit declares StringMaker<std::string_view> but the Catch2
# library is built without its definition, causing an unresolved symbol.
target_compile_features(Catch2 PUBLIC cxx_std_17)

if(NOT COMMAND catch_discover_tests)
	set(_wgfx_catch_extras "")
	if(DEFINED Catch2_SOURCE_DIR)
		set(_wgfx_catch_extras "${Catch2_SOURCE_DIR}/extras")
	elseif(DEFINED catch2_SOURCE_DIR)
		set(_wgfx_catch_extras "${catch2_SOURCE_DIR}/extras")
	endif()

	if(_wgfx_catch_extras AND EXISTS "${_wgfx_catch_extras}/Catch.cmake")
		list(APPEND CMAKE_MODULE_PATH "${_wgfx_catch_extras}")
	endif()

	include(Catch)
endif()

add_library(wgfx_public_headers OBJECT
	"src/public_headers_test.cpp")

target_link_libraries(wgfx_public_headers PRIVATE
	wgfx::wgfx)

target_compile_options(wgfx_public_headers PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4 /permissive->
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>)

# Target
add_executable(wgfx_tests
	"src/smoke_test.cpp"
	"src/version_test.cpp"
	"src/window_test.cpp"
	"src/renderer_test.cpp"
	"src/vulkan_test.cpp"
	"src/physical_device_test.cpp"
	"src/device_test.cpp"
	"src/swapchain_test.cpp"
	"src/frame_test.cpp"
)

target_include_directories(wgfx_tests PRIVATE
	${PROJECT_SOURCE_DIR}/src)

target_compile_definitions(wgfx_tests PRIVATE
	WGFX_EXPECTED_VERSION="${PROJECT_VERSION}"
	WGFX_EXPECTED_VERSION_MAJOR=${PROJECT_VERSION_MAJOR}
	WGFX_EXPECTED_VERSION_MINOR=${PROJECT_VERSION_MINOR}
	WGFX_EXPECTED_VERSION_PATCH=${PROJECT_VERSION_PATCH}
)

target_link_libraries(wgfx_tests PRIVATE
	wgfx::wgfx
	VulkanMemoryAllocator
	Catch2::Catch2WithMain
	Vulkan::Vulkan
)

catch_discover_tests(wgfx_tests DISCOVERY_MODE PRE_TEST)
