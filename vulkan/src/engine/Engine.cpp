#define VK_USE_PLATFORM_WIN32_KHR
#define GLFW_EXPOSE_NATIVE_WIN32
#include <windows.h>
#include "engine/Engine.h"
#include <GLFW/glfw3native.h>
#include <cstdio>
#include <cstring>
#include <algorithm>
#include <limits>

static void check(VkResult r, const char* what){
  if (r != VK_SUCCESS) fprintf(stderr, "[Vulkan] %s failed: %d\n", what, (int)r);
}

bool Engine::createInstance(){
  VkApplicationInfo app{};
  app.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO;
  app.pApplicationName = "vulkan_particles";
  app.apiVersion = VK_API_VERSION_1_3;
  const char* exts[] = { VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_WIN32_SURFACE_EXTENSION_NAME };
  VkInstanceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO;
  ci.pApplicationInfo = &app;
  ci.enabledExtensionCount = 2;
  ci.ppEnabledExtensionNames = exts;
  return vkCreateInstance(&ci, nullptr, &m_instance) == VK_SUCCESS;
}

bool Engine::createSurface(){
  VkWin32SurfaceCreateInfoKHR sci{};
  sci.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
  sci.hinstance = reinterpret_cast<HINSTANCE>(GetModuleHandle(nullptr));
  sci.hwnd = glfwGetWin32Window(m_window);
  return vkCreateWin32SurfaceKHR(m_instance, &sci, nullptr, &m_surface) == VK_SUCCESS;
}

bool Engine::pickPhysicalDevice(){
  uint32_t n = 0;
  vkEnumeratePhysicalDevices(m_instance, &n, nullptr);
  std::vector<VkPhysicalDevice> devs(n);
  vkEnumeratePhysicalDevices(m_instance, &n, devs.data());
  m_phys = VK_NULL_HANDLE;
  for (auto d : devs){
    VkPhysicalDeviceProperties p{};
    vkGetPhysicalDeviceProperties(d, &p);
    fprintf(stderr, "[phys] device: %s, type=%d, apiVersion=%d.%d.%d\n", 
            p.deviceName, p.deviceType, 
            VK_VERSION_MAJOR(p.apiVersion), VK_VERSION_MINOR(p.apiVersion), VK_VERSION_PATCH(p.apiVersion));
    // Prefer discrete GPU (e.g., NVIDIA RTX 5070) for best performance
    if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU){ m_phys = d; break; }
  }
  // Fallback to integrated GPU if no discrete found
  if (!m_phys){
    for (auto d : devs){
      VkPhysicalDeviceProperties p{};
      vkGetPhysicalDeviceProperties(d, &p);
      if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU){ m_phys = d; break; }
    }
  }
  if (!m_phys){
    for (auto d : devs){
      VkPhysicalDeviceProperties p{};
      vkGetPhysicalDeviceProperties(d, &p);
      if (p.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU){ m_phys = d; break; }
    }
  }
  if (!m_phys && !devs.empty()) m_phys = devs[0];
  
  // Check supported extensions
  uint32_t extCount = 0;
  vkEnumerateDeviceExtensionProperties(m_phys, nullptr, &extCount, nullptr);
  std::vector<VkExtensionProperties> exts(extCount);
  vkEnumerateDeviceExtensionProperties(m_phys, nullptr, &extCount, exts.data());
  fprintf(stderr, "[phys] supported extensions:\n");
  for (auto& e : exts) {
    fprintf(stderr, "  %s\n", e.extensionName);
  }
  
  return m_phys != VK_NULL_HANDLE;
}

bool Engine::createLogicalDevice(){
  fprintf(stderr, "[dev] famCount\n"); fflush(stderr);
  uint32_t famCount = 0;
  vkGetPhysicalDeviceQueueFamilyProperties(m_phys, &famCount, nullptr);
  std::vector<VkQueueFamilyProperties> fams(famCount);
  vkGetPhysicalDeviceQueueFamilyProperties(m_phys, &famCount, fams.data());
  m_queueFamily = UINT32_MAX;
  for (uint32_t i = 0; i < famCount; i++){
    if ((fams[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && (fams[i].queueFlags & VK_QUEUE_COMPUTE_BIT)){
      VkBool32 present = VK_FALSE;
      vkGetPhysicalDeviceSurfaceSupportKHR(m_phys, i, m_surface, &present);
      if (present){ m_queueFamily = i; break; }
    }
  }
  fprintf(stderr, "[dev] queueFamily=%u\n", m_queueFamily); fflush(stderr);
  if (m_queueFamily == UINT32_MAX) return false;

  float prio = 1.0f;
  VkDeviceQueueCreateInfo qci{};
  qci.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO;
  qci.queueFamilyIndex = m_queueFamily;
  qci.queueCount = 1;
  qci.pQueuePriorities = &prio;

  // Query supported features and enable dynamic rendering (required for vkCmdBeginRendering)
  VkPhysicalDeviceDynamicRenderingFeatures dynRend{};
  dynRend.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DYNAMIC_RENDERING_FEATURES;
  VkPhysicalDeviceFeatures2 feats2{};
  feats2.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2;
  feats2.pNext = &dynRend;
  vkGetPhysicalDeviceFeatures2(m_phys, &feats2);
  fprintf(stderr, "[dev] geometryShader=%d, tessellationShader=%d, dynamicRendering(supported)=%d\n", 
          feats2.features.geometryShader, feats2.features.tessellationShader, dynRend.dynamicRendering);
  dynRend.dynamicRendering = VK_TRUE;  // enable dynamic rendering feature

  const char* deviceExts[] = { VK_KHR_SWAPCHAIN_EXTENSION_NAME, "VK_KHR_dynamic_rendering" };
  VkDeviceCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO;
  ci.queueCreateInfoCount = 1;
  ci.pQueueCreateInfos = &qci;
  ci.pNext = &feats2;  // features via pNext chain (includes dynamic rendering)
  ci.enabledExtensionCount = 2;
  ci.ppEnabledExtensionNames = deviceExts;
  fprintf(stderr, "[dev] vkCreateDevice\n"); fflush(stderr);
  if (vkCreateDevice(m_phys, &ci, nullptr, &m_device) != VK_SUCCESS) return false;
  fprintf(stderr, "[dev] volkLoadDevice\n"); fflush(stderr);
  
  
  vkGetDeviceQueue(m_device, m_queueFamily, 0, &m_queue);

  fprintf(stderr, "[dev] cmdPool\n"); fflush(stderr);
  VkCommandPoolCreateInfo pci{};
  pci.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO;
  pci.queueFamilyIndex = m_queueFamily;
  pci.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
  check(vkCreateCommandPool(m_device, &pci, nullptr, &m_commandPool), "command pool");

  VkSemaphoreCreateInfo sci{};
  sci.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO;
  vkCreateSemaphore(m_device, &sci, nullptr, &m_imgAvailable);
  vkCreateSemaphore(m_device, &sci, nullptr, &m_renderFinished);
  VkFenceCreateInfo fi{};
  fi.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO;
  fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
  vkCreateFence(m_device, &fi, nullptr, &m_inFlight);

  fprintf(stderr, "[dev] vma\n"); fflush(stderr);
  // Initialize VMA with direct loader linking (no volk)
  VmaAllocatorCreateInfo vmaInfo{};
  vmaInfo.flags = 0;
  vmaInfo.physicalDevice = m_phys;
  vmaInfo.device = m_device;
  vmaInfo.instance = m_instance;
  vmaInfo.pVulkanFunctions = nullptr;  // Use direct loader linking
  if (vmaCreateAllocator(&vmaInfo, &m_vma) != VK_SUCCESS){
    fprintf(stderr, "[dev] VMA init failed\n");
    return false;
  }
  fprintf(stderr, "[dev] VMA initialized: %p\n", (void*)m_vma); fflush(stderr);
  return true;
}
bool Engine::init(uint32_t width, uint32_t height, const char* title){
  if (!glfwInit()){ fprintf(stderr, "[GLFW] init failed\n"); return false; }
  glfwWindowHint(GLFW_CLIENT_API, GLFW_NO_API);
  glfwWindowHint(GLFW_RESIZABLE, GLFW_TRUE);
  m_window = glfwCreateWindow((int)width, (int)height, title, nullptr, nullptr);
  if (!m_window){ fprintf(stderr, "[GLFW] window failed\n"); return false; }

  // Load vulkan-1.dll and get REAL proc addr functions BEFORE VK_SUCCESS,
  // because volk replaces the global vkGetInstanceProcAddr/vkGetDeviceProcAddr.
  HMODULE vulkan = LoadLibraryA("vulkan-1.dll");
  if (!vulkan){ fprintf(stderr, "[engine] vulkan-1.dll not found\n"); return false; }
  m_realGetInstanceProcAddr = (PFN_vkGetInstanceProcAddr)GetProcAddress(vulkan, "vkGetInstanceProcAddr");
  m_realGetDeviceProcAddr = (PFN_vkGetDeviceProcAddr)GetProcAddress(vulkan, "vkGetDeviceProcAddr");
  if (!m_realGetInstanceProcAddr || !m_realGetDeviceProcAddr){
    fprintf(stderr, "[engine] failed to get proc addr functions\n");
    FreeLibrary(vulkan);
    return false;
  }

  fprintf(stderr, "[engine] volk\n"); fflush(stderr);
  if (VK_SUCCESS != VK_SUCCESS){ fprintf(stderr, "[volk] init failed\n"); return false; }
  fprintf(stderr, "[engine] createInstance\n"); fflush(stderr);
  if (!createInstance()){ fprintf(stderr, "[Vulkan] instance failed\n"); return false; }
  fprintf(stderr, "[engine] volkLoadInstance\n"); fflush(stderr);
  
  
  fprintf(stderr, "[engine] createSurface\n"); fflush(stderr);
  if (!createSurface()){ fprintf(stderr, "[Vulkan] surface failed\n"); return false; }
  fprintf(stderr, "[engine] pickPhysicalDevice\n"); fflush(stderr);
  if (!pickPhysicalDevice()){ fprintf(stderr, "[Vulkan] no physical device\n"); return false; }
  fprintf(stderr, "[engine] createLogicalDevice\n"); fflush(stderr);
  if (!createLogicalDevice()){ fprintf(stderr, "[Vulkan] logical device failed\n"); return false; }
  fprintf(stderr, "[engine] createSwapchain\n"); fflush(stderr);
  if (!createSwapchain(width, height)){ fprintf(stderr, "[Vulkan] swapchain failed\n"); return false; }
  return true;
}

bool Engine::createSwapchain(uint32_t width, uint32_t height){
  fprintf(stderr, "[swap] before surfaceCaps\n"); fflush(stderr);
  VkSurfaceCapabilitiesKHR cap{};
  VkResult r = vkGetPhysicalDeviceSurfaceCapabilitiesKHR(m_phys, m_surface, &cap);
  fprintf(stderr, "[swap] surfaceCaps result=%d\n", (int)r); fflush(stderr);
  if (r != VK_SUCCESS) return false;
  
  fprintf(stderr, "[swap] before surfaceFormats\n"); fflush(stderr);
  uint32_t fmtCount = 0;
  r = vkGetPhysicalDeviceSurfaceFormatsKHR(m_phys, m_surface, &fmtCount, nullptr);
  fprintf(stderr, "[swap] surfaceFormats count=%u result=%d\n", fmtCount, (int)r); fflush(stderr);
  if (r != VK_SUCCESS) return false;
  
  fprintf(stderr, "[swap] getting format details\n"); fflush(stderr);
  vkGetPhysicalDeviceSurfaceFormatsKHR(m_phys, m_surface, &fmtCount, nullptr);
  std::vector<VkSurfaceFormatKHR> fmts(fmtCount);
  r = vkGetPhysicalDeviceSurfaceFormatsKHR(m_phys, m_surface, &fmtCount, fmts.data());
  fprintf(stderr, "[swap] format details result=%d count=%u\n", (int)r, fmtCount); fflush(stderr);
  if (r != VK_SUCCESS) return false;
  
  fprintf(stderr, "[swap] selecting format\n"); fflush(stderr);
  m_format = VK_FORMAT_B8G8R8A8_UNORM;
  for (auto& f : fmts) if (f.format == VK_FORMAT_B8G8R8A8_UNORM){ m_format = f.format; break; }
  
  fprintf(stderr, "[swap] calculating extent\n"); fflush(stderr);
  VkExtent2D ext = cap.currentExtent;
  fprintf(stderr, "[swap] currentExtent=%ux%u\n", ext.width, ext.height); fflush(stderr);
  if (ext.width == UINT32_MAX){
    fprintf(stderr, "[swap] getting window size\n"); fflush(stderr);
    int ww, wh; glfwGetWindowSize(m_window, &ww, &wh);
    fprintf(stderr, "[swap] window size=%dx%d\n", ww, wh); fflush(stderr);
    ext.width = (uint32_t)std::max((int)cap.minImageExtent.width, (int)std::min((int)cap.maxImageExtent.width, ww));
    ext.height = (uint32_t)std::max((int)cap.minImageExtent.height, (int)std::min((int)cap.maxImageExtent.height, wh));
  }
  fprintf(stderr, "[swap] final extent=%ux%u\n", ext.width, ext.height); fflush(stderr);
  m_extent = ext;
  
  fprintf(stderr, "[swap] creating swapchain\n"); fflush(stderr);
  VkSwapchainCreateInfoKHR ci{};
  ci.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR;
  ci.surface = m_surface;
  ci.minImageCount = std::max(2u, cap.minImageCount);
  ci.imageFormat = m_format;
  ci.imageColorSpace = VK_COLOR_SPACE_SRGB_NONLINEAR_KHR;
  ci.imageExtent = ext;
  ci.imageArrayLayers = 1;
  ci.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
  ci.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
  ci.preTransform = cap.currentTransform;
  ci.compositeAlpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
  ci.presentMode = VK_PRESENT_MODE_FIFO_KHR;
  ci.clipped = VK_TRUE;
  ci.oldSwapchain = m_swapchain;
  if (vkCreateSwapchainKHR(m_device, &ci, nullptr, &m_swapchain) != VK_SUCCESS) return false;

  for (auto& v : m_swapchainViews) vkDestroyImageView(m_device, v, nullptr);
  m_swapchainViews.clear(); m_swapchainImages.clear();
  uint32_t n = 0;
  vkGetSwapchainImagesKHR(m_device, m_swapchain, &n, nullptr);
  m_swapchainImages.resize(n);
  vkGetSwapchainImagesKHR(m_device, m_swapchain, &n, m_swapchainImages.data());
  for (auto img : m_swapchainImages){
    VkImageView v = VK_NULL_HANDLE;
    VkImageViewCreateInfo vi{};
    vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    vi.image = img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D; vi.format = m_format;
    vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    vkCreateImageView(m_device, &vi, nullptr, &v);
    m_swapchainViews.push_back(v);
  }
  return true;
}

void Engine::destroySwapchain(){
  for (auto v : m_swapchainViews) vkDestroyImageView(m_device, v, nullptr);
  m_swapchainViews.clear(); m_swapchainImages.clear();
  if (m_swapchain){ vkDestroySwapchainKHR(m_device, m_swapchain, nullptr); m_swapchain = VK_NULL_HANDLE; }
}

VkCommandBuffer Engine::beginSingleTime(){
  VkCommandBufferAllocateInfo ai{};
  ai.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO;
  ai.commandPool = m_commandPool; ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY; ai.commandBufferCount = 1;
  VkCommandBuffer cb = VK_NULL_HANDLE;
  vkAllocateCommandBuffers(m_device, &ai, &cb);
  VkCommandBufferBeginInfo bi{};
  bi.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO;
  bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
  vkBeginCommandBuffer(cb, &bi);
  return cb;
}

void Engine::endSingleTime(VkCommandBuffer cb){
  vkEndCommandBuffer(cb);
  VkSubmitInfo si{};
  si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  si.commandBufferCount = 1; si.pCommandBuffers = &cb;
  vkQueueSubmit(m_queue, 1, &si, VK_NULL_HANDLE);
  vkQueueWaitIdle(m_queue);
  vkFreeCommandBuffers(m_device, m_commandPool, 1, &cb);
}

void Engine::submitFrame(VkCommandBuffer cb){
  vkEndCommandBuffer(cb);
  VkPipelineStageFlags waitStage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
  VkSubmitInfo si{};
  si.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO;
  si.waitSemaphoreCount = 1; si.pWaitSemaphores = &m_imgAvailable; si.pWaitDstStageMask = &waitStage;
  si.commandBufferCount = 1; si.pCommandBuffers = &cb;
  si.signalSemaphoreCount = 1; si.pSignalSemaphores = &m_renderFinished;
  vkQueueSubmit(m_queue, 1, &si, m_inFlight);
  vkFreeCommandBuffers(m_device, m_commandPool, 1, &cb);
}

void Engine::waitIdle(){ vkDeviceWaitIdle(m_device); }

bool Engine::acquireNext(VkCommandBuffer cb, uint32_t* imageIndex){
  (void)cb;
  vkWaitForFences(m_device, 1, &m_inFlight, VK_TRUE, UINT64_MAX);
  vkResetFences(m_device, 1, &m_inFlight);
  VkResult r = vkAcquireNextImageKHR(m_device, m_swapchain, UINT64_MAX, m_imgAvailable, VK_NULL_HANDLE, imageIndex);
  if (r == VK_ERROR_OUT_OF_DATE_KHR) return false;
  return r == VK_SUCCESS || r == VK_SUBOPTIMAL_KHR;
}

void Engine::present(uint32_t imageIndex){
  VkPresentInfoKHR pi{};
  pi.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR;
  pi.waitSemaphoreCount = 1; pi.pWaitSemaphores = &m_renderFinished;
  pi.swapchainCount = 1; pi.pSwapchains = &m_swapchain; pi.pImageIndices = &imageIndex;
  vkQueuePresentKHR(m_queue, &pi);
}

void Engine::shutdown(){
  waitIdle();
  destroySwapchain();
  if (m_vma) vmaDestroyAllocator(m_vma);
  if (m_inFlight) vkDestroyFence(m_device, m_inFlight, nullptr);
  if (m_imgAvailable) vkDestroySemaphore(m_device, m_imgAvailable, nullptr);
  if (m_renderFinished) vkDestroySemaphore(m_device, m_renderFinished, nullptr);
  if (m_commandPool) vkDestroyCommandPool(m_device, m_commandPool, nullptr);
  if (m_device) vkDestroyDevice(m_device, nullptr);
  if (m_surface) vkDestroySurfaceKHR(m_instance, m_surface, nullptr);
  if (m_instance) vkDestroyInstance(m_instance, nullptr);
  if (m_window) glfwDestroyWindow(m_window);
  glfwTerminate();
}
