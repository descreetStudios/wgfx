include(FetchContent)

# wcore
if(NOT TARGET wcore::wcore)
	FetchContent_Declare(wcore
		GIT_REPOSITORY https://github.com/descreetStudios/wcore.git
		GIT_TAG v1.0.2
		GIT_SHALLOW TRUE)

	FetchContent_MakeAvailable(wcore)
endif()

# Vulkan loader and headers from the installed SDK
find_package(Vulkan REQUIRED)

# Vulkan Memory Allocator
if(NOT TARGET VulkanMemoryAllocator)
	FetchContent_Declare(VulkanMemoryAllocator
		GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
		GIT_TAG v3.5.0
		GIT_SHALLOW TRUE)

	FetchContent_MakeAvailable(VulkanMemoryAllocator)
endif()

# GLM
if(NOT TARGET glm::glm)
	FetchContent_Declare(glm
		GIT_REPOSITORY https://github.com/g-truc/glm.git
		GIT_TAG 1.0.3
		GIT_SHALLOW TRUE)

	FetchContent_MakeAvailable(glm)
endif()