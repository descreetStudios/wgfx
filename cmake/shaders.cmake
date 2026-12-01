find_program(WGFX_GLSLC_EXECUTABLE
	NAMES glslc
	HINTS "$ENV{VULKAN_SDK}/Bin" "$ENV{VULKAN_SDK}/bin"
	DOC "glslc from the Vulkan SDK")

if(NOT WGFX_GLSLC_EXECUTABLE)
	message(FATAL_ERROR
		"glslc was not found. Install the Vulkan SDK "
		"or add glslc to PATH.")
endif()

set(WGFX_SHADER_OUTPUT_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")
file(MAKE_DIRECTORY "${WGFX_SHADER_OUTPUT_DIR}")

function(wgfx_compile_shader SOURCE SYMBOL OUTPUT_VAR)
	get_filename_component(_name "${SOURCE}" NAME_WE)
	get_filename_component(_ext "${SOURCE}" EXT)

	if(_ext STREQUAL ".vert")
		set(_stage vert)
	elseif(_ext STREQUAL ".frag")
		set(_stage frag)
	elseif(_ext STREQUAL ".comp")
		set(_stage comp)
	else()
		message(FATAL_ERROR
			"wgfx_compile_shader: unsupported stage "
			"'${_ext}' for ${SOURCE}")
	endif()

	set(_initializer
		"${WGFX_SHADER_OUTPUT_DIR}/${_name}_${_stage}.inc")
	set(_header
		"${WGFX_SHADER_OUTPUT_DIR}/${_name}_${_stage}.hpp")

	add_custom_command(
		OUTPUT "${_header}"
		BYPRODUCTS "${_initializer}"
		COMMAND "${WGFX_GLSLC_EXECUTABLE}"
			"${SOURCE}"
			--target-env=vulkan1.3
			-O
			-mfmt=c
			-o "${_initializer}"
		COMMAND "${CMAKE_COMMAND}"
			"-DINPUT=${_initializer}"
			"-DOUTPUT=${_header}"
			"-DSYMBOL=${SYMBOL}"
			"-DSOURCE=${SOURCE}"
			-P "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/embed_shader.cmake"
		DEPENDS
			"${SOURCE}"
			"${CMAKE_CURRENT_FUNCTION_LIST_DIR}/embed_shader.cmake"
		COMMENT "Compiling shader ${_name}${_ext}"
		VERBATIM)

	set(${OUTPUT_VAR} "${_header}" PARENT_SCOPE)
endfunction()