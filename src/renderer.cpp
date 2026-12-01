#include <wgfx/renderer.hpp>

#include <string>
#include <utility>
#include <exception>

#include <wcore/log.hpp>

#include "vulkan/common.hpp"
#include "vulkan/context.hpp"
#include "vulkan/presenter.hpp"

namespace wgfx
{
	static vulkan::InstanceDesc to_instance_desc(
		const RendererDesc& desc)
	{
		vulkan::InstanceDesc out{};
		out.appName = desc.appName.empty() ?
			"wgfx app" : std::string{ desc.appName };
		out.engineName = desc.engineName.empty() ?
			"wgfx" : std::string{ desc.engineName };
		out.appVersion = desc.appVersion;
#ifdef WGFX_DEBUG
		out.enableValidation = desc.enableValidation;
#else
		out.enableValidation = false;
#endif
		out.enableDebugUtils = true;
		return out;
	}

	struct Renderer::Impl
	{
		explicit Impl(const RendererDesc& desc,
			const NativeWindow& window)
			: context{ to_instance_desc(desc), window }
			, presenter{ context }
			, width{ window.width }
			, height{ window.height }
			, clearColor{ desc.clearColor }
		{
			const auto& queues{ context.queues() };
			WCORE_INFO(
				"Vulkan context created (api: {}.{}.{}, device: {}, "
				"graphics queue: {}, present queue: {}, validation: {}, "
				"debug utils: {}, surface: {})",
				VK_VERSION_MAJOR(context.api_version()),
				VK_VERSION_MINOR(context.api_version()),
				VK_VERSION_PATCH(context.api_version()),
				context.device_name(),
				queues.graphics ? static_cast<int>(*queues.graphics) : -1,
				queues.present ? static_cast<int>(*queues.present) : -1,
				context.validation_enabled(),
				context.debug_utils_enabled(),
				context.has_surface());

			if (context.has_swapchain())
			{
				const vulkan::Swapchain& swapchain{
					context.swapchain() };
				WCORE_INFO(
					"Vulkan swapchain ready ({}x{}, {} images, "
					"format {})", swapchain.width(),
					swapchain.height(), swapchain.image_count(),
					static_cast<int>(swapchain.format()));
			}
			else
			{
				WCORE_INFO(
					"Vulkan swapchain not created "
					"(no surface or zero-sized window)");
			}
		}

		vulkan::Context context;
		vulkan::Presenter presenter;

		unsigned width{ 0 };
		unsigned height{ 0 };
		glm::vec4 clearColor{ 0.05f, 0.06f, 0.09f, 1.0f };

		u64 nextMesh{ 1 };
		u64 nextMaterial{ 1 };
		u64 nextTexture{ 1 };
	};

	Renderer::Renderer(std::unique_ptr<Impl> impl)
		: mImpl{ std::move(impl) }
	{
	}

	Renderer::~Renderer() = default;

	std::unique_ptr<Renderer> Renderer::create(
		const RendererDesc& desc, const NativeWindow& window)
	{
		return std::unique_ptr<Renderer>{
			new Renderer{ std::make_unique<Impl>(desc, window) } };
	}

	unsigned Renderer::api_version() const noexcept
	{
		return mImpl->context.api_version();
	}

	bool Renderer::has_surface() const noexcept
	{
		return mImpl->context.has_surface();
	}

	bool Renderer::has_swapchain() const noexcept
	{
		return mImpl->context.has_swapchain();
	}

	unsigned Renderer::swapchain_image_count() const noexcept
	{
		return mImpl->context.swapchain().image_count();
	}

	glm::vec4 Renderer::clear_color() const noexcept
	{
		return mImpl->clearColor;
	}

	void Renderer::set_clear_color(glm::vec4 color) noexcept
	{
		mImpl->clearColor = color;
	}

	MeshHandle Renderer::create_mesh(const MeshDesc&)
	{
		return MeshHandle{ mImpl->nextMesh++ };
	}

	void Renderer::destroy_mesh(MeshHandle)
	{
		// TODO: Destroy GPU resource here;
	}

	MaterialHandle Renderer::create_material(const MaterialDesc&)
	{
		return MaterialHandle{ mImpl->nextMaterial++ };
	}

	void Renderer::destroy_material(MaterialHandle)
	{
		// TODO: Destroy GPU resource here;
	}

	void Renderer::resize(unsigned width, unsigned height)
	{
		mImpl->width = width;
		mImpl->height = height;
		mImpl->presenter.release();

		try
		{
			mImpl->context.resize(width, height);
			mImpl->presenter.recreate(mImpl->context);
		}
		catch (const std::exception& ex)
		{
			WCORE_ERROR(
				"failed to recreate swapchain: {}", ex.what());
		}
	}

	void Renderer::render(const RenderFrame&)
	{
		if (mImpl->presenter.needs_recreate())
			resize(mImpl->width, mImpl->height);

		VkClearColorValue clear{};
		const glm::vec4& color{ mImpl->clearColor };
		clear.float32[0] = color.r;
		clear.float32[1] = color.g;
		clear.float32[2] = color.b;
		clear.float32[3] = color.a;

		const VkResult result{ mImpl->presenter.render(
			mImpl->context, clear) };

		if (result != VK_SUCCESS &&
			result != VK_SUBOPTIMAL_KHR &&
			result != VK_ERROR_OUT_OF_DATE_KHR &&
			result != VK_ERROR_SURFACE_LOST_KHR)
		{
			WCORE_ERROR("failed to render frame: {}",
				vulkan::result_name(result));
		}
	}
} // namespace wgfx