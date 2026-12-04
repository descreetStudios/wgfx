include(FetchContent)

# glfw
if(NOT TARGET glfw)
	FetchContent_Declare(glfw
		GIT_REPOSITORY https://github.com/glfw/glfw.git
		GIT_TAG 3.5.1
		GIT_SHALLOW TRUE)

	FetchContent_MakeAvailable(glfw)
endif()

# cgltf
FetchContent_Declare(cgltf
	GIT_REPOSITORY https://github.com/jkuhlmann/cgltf.git
	GIT_TAG v1.15
	GIT_SHALLOW TRUE)

FetchContent_MakeAvailable(cgltf)

# stb (stb_image)
FetchContent_Declare(stb
	GIT_REPOSITORY https://github.com/nothings/stb.git
	GIT_TAG f6021840fdbf09260046eb4b67b53cc7c644869a)

FetchContent_MakeAvailable(stb)

enable_language(C)

add_library(wgfx_cgltf STATIC
	"src/cgltf_impl.c"
)

target_include_directories(wgfx_cgltf PUBLIC
	"${cgltf_SOURCE_DIR}"
)

target_compile_options(wgfx_cgltf PRIVATE
	$<$<C_COMPILER_ID:MSVC>:/W0>
	$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>
)

add_library(wgfx_stb STATIC
	"src/stb_impl.c"
)

target_include_directories(wgfx_stb PUBLIC
	"${stb_SOURCE_DIR}"
)

target_compile_options(wgfx_stb PRIVATE
	$<$<C_COMPILER_ID:MSVC>:/W0>
	$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>
)

add_library(wgfx_mikktspace STATIC
	"src/mikktspace/mikktspace.c"
)

target_compile_options(wgfx_mikktspace PRIVATE
	$<$<C_COMPILER_ID:MSVC>:/W0>
	$<$<NOT:$<C_COMPILER_ID:MSVC>>:-w>
)

add_executable(wgfx_sandbox 
	"src/main.cpp"
	"src/window.cpp"
	"src/scene.cpp"
	"src/gltf_loader.cpp"
	"src/path.cpp"
)

target_link_libraries(wgfx_sandbox 
PRIVATE 
	wgfx::wgfx
	glfw
	wgfx_cgltf
	wgfx_stb
	wgfx_mikktspace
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
