include(FetchContent)

# Catch2
FetchContent_Declare(Catch2
	GIT_REPOSITORY https://github.com/catchorg/Catch2.git
	GIT_TAG v3.16.1
	GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(Catch2)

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

# Target
add_executable(wgfx_tests
	"smoke_test.cpp"
	"version_test.cpp"
	"window_test.cpp"
	"renderer_test.cpp"
	"vulkan_test.cpp"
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
	Catch2::Catch2WithMain
	Vulkan::Vulkan
)

catch_discover_tests(wgfx_tests DISCOVERY_MODE PRE_TEST)
