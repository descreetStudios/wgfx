#include <wcore/log.hpp>
#include <wcore/version.hpp>

#include <wgfx/version.hpp>

int main()
{
	wcore::log::init();

	WCORE_INFO("wgfx v{} sandbox running! Using wcore v{}",
		wgfx::CurrentVersionString, wcore::CurrentVersionString);
}