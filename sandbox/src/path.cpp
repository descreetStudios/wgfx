#include "path.hpp"

#include <string>
#include <system_error>

#if defined(_WIN32)
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#include <wcore/types.hpp>
#endif

namespace fs = std::filesystem;

fs::path executable_path() {
#if defined(_WIN32)
	std::wstring buf(MAX_PATH, L'\0');
	for (;;) {
		const DWORD n{ GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size())) };
		if (n == 0) return {};
		if (n < buf.size()) {
			buf.resize(n);
			break;
		}
		buf.resize(buf.size() * 2);
	}
	return fs::path(buf);

#elif defined(__APPLE__)
	u32 size{ 0 };
	_NSGetExecutablePath(nullptr, &size);
	std::string buf(size, '\0');
	if (_NSGetExecutablePath(buf.data(), &size) != 0) return {};

	std::error_code ec;
	fs::path p{ fs::weakly_canonical(fs::path(buf.c_str()), ec) };
	return ec ? fs::path{} : p;

#elif defined(__linux__)
	std::error_code ec;
	fs::path p{ fs::read_symlink("/proc/self/exe", ec) };
	return ec ? fs::path{} : p;

#else
#error "paths::executable_path() is not implemented for this platform"
#endif
}

fs::path executable_dir() {
	const fs::path exe{ executable_path() };
	return exe.empty() ? fs::path{} : exe.parent_path();
}

bool set_cwd_relative_to_exe(const fs::path& relative) {
	const fs::path dir{ executable_dir() };
	if (dir.empty()) return false;

	std::error_code ec;
	fs::current_path((dir / relative).lexically_normal(), ec);
	return !ec;
}
