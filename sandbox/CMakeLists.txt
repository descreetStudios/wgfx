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

if(WGFX_WINDOW_PLATFORM_DEFS)
	target_compile_definitions(wgfx_sandbox PRIVATE 
		${WGFX_WINDOW_PLATFORM_DEFS})
endif()

target_compile_options(wgfx_sandbox PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>)
