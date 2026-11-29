#include <catch2/catch_test_macros.hpp>

#include <wgfx/version.hpp>

#include <string>

TEST_CASE("version matches the CMake project version", "[version]")
{
	REQUIRE(wgfx::CurrentVersion.major == WGFX_EXPECTED_VERSION_MAJOR);
	REQUIRE(wgfx::CurrentVersion.minor == WGFX_EXPECTED_VERSION_MINOR);
	REQUIRE(wgfx::CurrentVersion.patch == WGFX_EXPECTED_VERSION_PATCH);

	REQUIRE(std::string{ wgfx::version_string() } == WGFX_EXPECTED_VERSION);
	REQUIRE(wgfx::to_string(wgfx::CurrentVersion) == WGFX_EXPECTED_VERSION);
	REQUIRE(wgfx::version() == wgfx::CurrentVersion);
}

TEST_CASE("version string is stable", "[version]")
{
	REQUIRE(wgfx::version_str() != nullptr);
	REQUIRE(std::string{ wgfx::version_string() } ==
		std::string{ wgfx::CurrentVersionString });
}
