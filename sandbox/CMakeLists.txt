include(FetchContent)

# glfw
if(NOT TARGET glfw)
	FetchContent_Declare(glfw
		GIT_REPOSITORY https://github.com/glfw/glfw.git
		GIT_TAG 3.5.1
		GIT_SHALLOW TRUE)

	FetchContent_MakeAvailable(glfw)
endif()

add_executable(wgfx_sandbox 
	"src/main.cpp"
	"src/window.cpp"
	"src/scene.cpp"
)

target_link_libraries(wgfx_sandbox 
PRIVATE 
	wgfx::wgfx
	glfw
)

if(APPLE)
	target_sources(wgfx_sandbox PRIVATE "src/window.mm")
	find_library(COCOA_LIBRARY Cocoa REQUIRED)
	find_library(QUARTZCORE_LIBRARY QuartzCore REQUIRED)
	target_link_libraries(wgfx_sandbox PRIVATE
		${COCOA_LIBRARY}
		${QUARTZCORE_LIBRARY})
endif()

if(WGFX_WINDOW_PLATFORM_DEFS)
	target_compile_definitions(wgfx_sandbox PRIVATE 
		${WGFX_WINDOW_PLATFORM_DEFS})
endif()

target_compile_options(wgfx_sandbox PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>)
