add_executable(wgfx_sandbox main.cpp)
target_link_libraries(wgfx_sandbox PRIVATE wgfx::wgfx)

target_compile_options(wgfx_sandbox PRIVATE
	$<$<CXX_COMPILER_ID:MSVC>:/W4>
	$<$<NOT:$<CXX_COMPILER_ID:MSVC>>:-Wall -Wextra -Wpedantic>)
