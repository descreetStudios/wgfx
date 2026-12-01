# Wraps a glslc -mfmt=c initializer list in a C++ header.
#
# Required:
#   INPUT: the .inc file produced by glslc
#   OUTPUT: the .hpp file to write
#   SYMBOL: the C++ array name

if(NOT DEFINED INPUT OR NOT DEFINED OUTPUT OR NOT DEFINED SYMBOL)
	message(FATAL_ERROR
		"embed_shader.cmake requires INPUT, OUTPUT and SYMBOL")
endif()

file(READ "${INPUT}" _words)
string(STRIP "${_words}" _words)

file(WRITE "${OUTPUT}"
"// Generated from ${SOURCE} by glslc. Do not edit.\n"
"#pragma once\n"
"\n"
"#include <wcore/types.hpp>\n"
"\n"
"namespace wgfx::vulkan::shaders\n"
"{\n"
"\tinline constexpr u32 ${SYMBOL}[] =\n"
"${_words};\n"
"}\n")