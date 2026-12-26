#pragma once
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <vector>
#include <cstdint>

class Engine;

// Offscreen HDR pipeline: ping-pong trail buffers (R16G16B16A16A1_SFLOAT),
// bloom extract + separable blur chain, and an ACES composite to the swapchain.
// All passes use dynamic rendering; images stay in VK_IMAGE_LAYOUT_GENERAL.
class Renderer {
public:
  bool init(Engine& eng);
  void destroy();
  void resize(uint32_t w, uint32_t h);

  uint32_t width() const { return m_w; }
  uint32_t height() const { return m_h; }
  VkImageView trailView(int idx) const { return m_trailViews[idx]; }
  VkImageView bloomView(int idx) const { return m_bloomViews[idx]; }

  void recordDecay(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float decay);
  void recordBright(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float threshold);
  void recordBlur(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float dx, float dy);
  void recordComposite(VkCommandBuffer cmd, VkImageView scene, VkImageView bloom,
                       float intensity, float exposure, float audioHigh, float audioReact,
                       VkImageView target);
  
  // Clear trail and bloom buffers to zero (call after resize)
  void clearBuffers();

private:
  bool createImage(uint32_t w, uint32_t h, VkImageUsageFlags usage, VkImage& img, VmaAllocation& alloc, VkImageView& view);
  void destroyImages();
  bool createPipelines();
  void destroyPipelines();
  bool createDescriptorResources();

  Engine* m_eng = nullptr;
  VkDevice m_device = VK_NULL_HANDLE;
  VmaAllocator m_vma = VK_NULL_HANDLE;
  uint32_t m_w = 0, m_h = 0;

  VkImage m_trail[2] = {}; VmaAllocation m_trailAlloc[2] = {}; VkImageView m_trailViews[2] = {};
  VkImage m_bloom[2] = {}; VmaAllocation m_bloomAlloc[2] = {}; VkImageView m_bloomViews[2] = {};

  VkDescriptorSetLayout m_dsLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_dsPool = VK_NULL_HANDLE;
  VkDescriptorSet m_sets[5] = {};

  VkPipelineLayout m_pipeLayout = VK_NULL_HANDLE;
  VkRenderPass m_renderPass = VK_NULL_HANDLE;
  VkSampler m_sampler = VK_NULL_HANDLE;
  VkPipeline m_decayPipe = VK_NULL_HANDLE, m_brightPipe = VK_NULL_HANDLE,
              m_blurPipe = VK_NULL_HANDLE, m_compositePipe = VK_NULL_HANDLE;
};