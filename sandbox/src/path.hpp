#pragma once

#include <filesystem>

std::filesystem::path executable_path();
std::filesystem::path executable_dir();
bool set_cwd_relative_to_exe(const std::filesystem::path& relative = ".");