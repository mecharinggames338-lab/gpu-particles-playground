// VMA implementation translation unit.
// VMA_IMPLEMENTATION must be defined in exactly one TU. volk.h is included
// first so VK_NO_PROTOTYPES is set before vk_mem_alloc.h is processed, which
// makes VMA take its dynamic (function-pointer) Vulkan path, consistent with
// the pVulkanFunctions wiring in Engine.cpp.
#define VMA_IMPLEMENTATION
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>