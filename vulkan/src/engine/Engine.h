#pragma once
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <cstdint>
#include <string>

// Thin Vulkan 1.3 engine core: window, surface, device, queues, VMA allocator,
// command pool, swapchain and frame synchronization. Dynamic rendering is used
// everywhere (no VkRenderPass), so no framebuffers are created here.
class Engine {
public:
  bool init(uint32_t width, uint32_t height, const char* title);
  void shutdown();

  VkInstance        instance()   const { return m_instance; }
  VkPhysicalDevice  physical()   const { return m_phys; }
  VkDevice          device()     const { return m_device; }
  VmaAllocator      vma()        const { return m_vma; }
  VkQueue           queue()      const { return m_queue; }
  uint32_t          queueFamily()const { return m_queueFamily; }
  GLFWwindow*       window()     const { return m_window; }
  VkFormat          format()     const { return m_format; }
  VkExtent2D        extent()     const { return m_extent; }
  uint32_t          frameCount() const { return (uint32_t)m_swapchainImages.size(); }
  const std::vector<VkImage>&   swapchainImages() const { return m_swapchainImages; }
  const std::vector<VkImageView>& swapchainViews() const { return m_swapchainViews; }
  VkCommandPool     commandPool() const { return m_commandPool; }

  // (re)create the swapchain for a new extent; returns false on failure.
  bool createSwapchain(uint32_t width, uint32_t height);
  void destroySwapchain();

  // one-shot command buffer helpers
  VkCommandBuffer beginSingleTime();
  void endSingleTime(VkCommandBuffer cb);
  void waitIdle();

  // frame pacing
  bool acquireNext(VkCommandBuffer cb, uint32_t* imageIndex);
  void submitFrame(VkCommandBuffer cb);
  void present(uint32_t imageIndex);

private:
  bool createInstance();
  bool pickPhysicalDevice();
  bool createLogicalDevice();
  bool createSurface();

  GLFWwindow*  m_window = nullptr;
  VkInstance   m_instance = VK_NULL_HANDLE;
  VkSurfaceKHR m_surface = VK_NULL_HANDLE;
  VkPhysicalDevice m_phys = VK_NULL_HANDLE;
  VkDevice     m_device = VK_NULL_HANDLE;
  VmaAllocator m_vma = VK_NULL_HANDLE;
  VkQueue      m_queue = VK_NULL_HANDLE;
  uint32_t     m_queueFamily = 0;
  VkCommandPool m_commandPool = VK_NULL_HANDLE;

  VkSwapchainKHR m_swapchain = VK_NULL_HANDLE;
  std::vector<VkImage> m_swapchainImages;
  std::vector<VkImageView> m_swapchainViews;
  VkFormat m_format = VK_FORMAT_B8G8R8A8_UNORM;
  VkExtent2D m_extent = {0, 0};

  VkSemaphore m_imgAvailable = VK_NULL_HANDLE;
  VkSemaphore m_renderFinished = VK_NULL_HANDLE;
  VkFence     m_inFlight = VK_NULL_HANDLE;

  // Real Vulkan loader functions (loaded before volkInitialize replaces them).
  PFN_vkGetInstanceProcAddr m_realGetInstanceProcAddr = nullptr;
  PFN_vkGetDeviceProcAddr   m_realGetDeviceProcAddr   = nullptr;
};