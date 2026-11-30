#include "instance.hpp"

#include <algorithm>
#include <string_view>
#include <vector>

#include <wgfx/version.hpp>

#include "common.hpp"
#include "debug_messenger.hpp"

namespace wgfx::vulkan
{
	static constexpr const char* ValidationLayerName{
		"VK_LAYER_KHRONOS_validation" };

	static unsigned query_api_version()
	{
		const auto fn = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(
			vkGetInstanceProcAddr(nullptr, "vkEnumerateInstanceVersion"));

		unsigned version{ VK_API_VERSION_1_0 };
		if (fn) fn(&version);

		return version;
	}

	static std::vector<VkLayerProperties> available_layers()
	{
		unsigned count{};
		vkEnumerateInstanceLayerProperties(&count, nullptr);
		std::vector<VkLayerProperties> properties(count);
		vkEnumerateInstanceLayerProperties(
			&count, properties.data());
		return properties;
	}

	static std::vector<VkExtensionProperties> available_extensions()
	{
		unsigned count{};
		vkEnumerateInstanceExtensionProperties(
			nullptr, &count, nullptr);
		std::vector<VkExtensionProperties> properties(count);
		vkEnumerateInstanceExtensionProperties(
			nullptr, &count, properties.data());
		return properties;
	}

	static bool has_layer(
		const std::vector<VkLayerProperties>& properties,
		std::string_view name)
	{
		return std::any_of(properties.begin(), properties.end(),
			[name](const VkLayerProperties& p)
			{ return name == p.layerName; });
	}

	static bool has_extension(
		const std::vector<VkExtensionProperties>& properties,
		std::string_view name)
	{
		return std::any_of(properties.begin(), properties.end(),
			[name](const VkExtensionProperties& p)
			{ return name == p.extensionName; });
	}

	Instance::Instance(const InstanceDesc& desc)
	{
		mAPIVersion = std::min(VK_API_VERSION_1_3, query_api_version());

		const auto layers = available_layers();
		const auto extensions = available_extensions();

		const bool wantValidation{
			desc.enableValidation &&
			has_layer(layers, ValidationLayerName) };
		const bool wantDebugUtils{
			desc.enableDebugUtils &&
			has_extension(extensions,
				VK_EXT_DEBUG_UTILS_EXTENSION_NAME) };

		std::vector<const char*> enabledLayers;
		std::vector<const char*> enabledExtensions;

		if (desc.windowSystem != WindowSystem::Unknown)
		{
			enabledExtensions.push_back(
				VK_KHR_SURFACE_EXTENSION_NAME);

			switch (desc.windowSystem)
			{
#if defined(VK_USE_PLATFORM_WIN32_KHR)
			case WindowSystem::Win32:
				enabledExtensions.push_back(
					VK_KHR_WIN32_SURFACE_EXTENSION_NAME);
				break;
#endif
#if defined(VK_USE_PLATFORM_XLIB_KHR)
			case WindowSystem::Xlib:
				enabledExtensions.push_back(
					VK_KHR_XLIB_SURFACE_EXTENSION_NAME);
				break;
#endif
#if defined(VK_USE_PLATFORM_WAYLAND_KHR)
			case WindowSystem::Wayland:
				enabledExtensions.push_back(
					VK_KHR_WAYLAND_SURFACE_EXTENSION_NAME);
				break;
#endif
#if defined(VK_USE_PLATFORM_METAL_EXT)
			case WindowSystem::MacOS:
				enabledExtensions.push_back(
					VK_EXT_METAL_SURFACE_EXTENSION_NAME);
				break;
#endif
			default:
				break;
			}
		}

		if (wantValidation)
			enabledLayers.push_back(ValidationLayerName);
		if (wantDebugUtils)
			enabledExtensions.push_back(
				VK_EXT_DEBUG_UTILS_EXTENSION_NAME);

		for (const char* name : enabledExtensions)
		{
			if (!has_extension(extensions, name))
				fail(VK_ERROR_EXTENSION_NOT_PRESENT,
					std::string{ "enabling " } + name);
		}

		Version version{ wgfx::version() };
		VkApplicationInfo app{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
		app.pApplicationName = desc.appName.c_str();
		app.applicationVersion = VK_MAKE_VERSION(desc.appVersion, 0, 0);
		app.pEngineName = desc.engineName.c_str();
		app.engineVersion = VK_MAKE_VERSION(
			version.major, version.minor, version.patch);
		app.apiVersion = mAPIVersion;

		VkDebugUtilsMessengerCreateInfoEXT messengerInfo{
			default_messenger_info() };

		VkInstanceCreateInfo ci{ VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
		ci.pApplicationInfo = &app;
		ci.enabledLayerCount = static_cast<unsigned>(enabledLayers.size());
		ci.ppEnabledLayerNames = enabledLayers.data();
		ci.enabledExtensionCount = static_cast<unsigned>(enabledExtensions.size());
		ci.ppEnabledExtensionNames = enabledExtensions.data();
		if (wantDebugUtils)
			ci.pNext = &messengerInfo;

		const VkResult result{ vkCreateInstance(&ci, nullptr, &mInstance) };
		if (result != VK_SUCCESS)
			fail(result, "vkCreateInstance");

		mValidationEnabled = wantValidation;
		mDebugUtilsEnabled = wantDebugUtils;
	}

	Instance::~Instance()
	{
		if (mInstance != VK_NULL_HANDLE)
			vkDestroyInstance(mInstance, nullptr);
	}

	PFN_vkVoidFunction Instance::proc(
		const char* name) const noexcept
	{
		return instance_proc(mInstance, name);
	}
} // namespace wgfx::vulkan
