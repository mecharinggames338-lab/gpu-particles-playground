#pragma once
#include <vulkan/vulkan.h>
#include <vk_mem_alloc.h>
#include <glm/glm.hpp>
#include <vector>
#include <cstdint>

class Engine;

struct Particle { glm::vec4 pos; glm::vec4 vel; };

struct BlackHole {
  glm::vec4 posAndMass;      // xyz + mass
  glm::vec4 colorAndFlags;   // xyz disk color, w flags (+1 attract / -1 repel / 0 off)
  float spin = 0.0f;
};

// per-frame simulation + draw parameters
struct ParticleParams {
  float dt = 0.016f, time = 0.0f;
  float gravity = 1500.0f, turbulence = 1.0f, damping = 0.0f, maxSpeed = 140.0f;
  glm::vec3 rayOrigin{0}, rayDir{0,0,-1};
  float mouseForce = 300.0f, mouseRadius = 40.0f, bound = 400.0f;
  float bass = 0, mid = 0, high = 0, react = 0;
  int mouseMode = 0;      // 0 none, 1 attract, 2 repel
  int bhCount = 0;
  uint32_t count = 1000000;
  // draw
  float pointSize = 1.4f, brightness = 0.12f;
  int palette = 0;
};

// push-constant mirrors (must match the GLSL layout(push_constant) blocks)
struct ComputePush {
  glm::vec4 rayOrigin, rayDir, p0, p1, p2, p3;
  uint32_t count;
};
struct ParticleVertPush { glm::mat4 view, proj; float pointSize, bass, react, pad; };
struct ParticleFragPush { float brightness, maxSpeed; int palette; float audioHigh, audioReact; };
struct BhPush { glm::vec4 center, right, up, color, misc; glm::mat4 view, proj; };

// Encapsulated GPU particle system: 1M+ particles simulated in a compute shader,
// up to 16 black-hole gravity centers (CPU N-Body), additive point rendering and
// billboard accretion disks. Uses dynamic rendering + synchronization2.
class GpuParticleSystem {
public:
  bool init(Engine& eng, uint32_t count);
  void destroy();

  // record a compute dispatch + memory barrier into cmd
  void dispatchCompute(VkCommandBuffer cmd, const ParticleParams& p);
  // record additive point rendering into the given HDR target
  void recordDraw(VkCommandBuffer cmd, const ParticleParams& p,
                  const glm::mat4& view, const glm::mat4& proj,
                  VkImageView target, uint32_t w, uint32_t h);
  // record black-hole billboard quads into the given HDR target
  void recordBlackHoles(VkCommandBuffer cmd, const ParticleParams& p,
                        const glm::mat4& view, const glm::mat4& proj,
                        const std::vector<BlackHole>& bhs, int sel, int hover,
                        VkImageView target, uint32_t w, uint32_t h);

  // upload a CPU-side particle array (staging copy) and black-hole array
  void uploadParticles(const Particle* data, uint32_t count);
  void updateBlackHoles(const std::vector<BlackHole>& bhs);

  VkDescriptorSet descriptorSet() const { return m_set; }

private:
  bool createDescriptorSetLayout();
  bool createPipelines();
  void destroyPipelines();

  Engine* m_eng = nullptr;
  VkDevice m_device = VK_NULL_HANDLE;
  VmaAllocator m_vma = VK_NULL_HANDLE;

  VkBuffer m_particleBuf = VK_NULL_HANDLE; VmaAllocation m_particleAlloc = VK_NULL_HANDLE;
  VkBuffer m_bhBuf = VK_NULL_HANDLE;       VmaAllocation m_bhAlloc = VK_NULL_HANDLE;
  void* m_bhMapped = nullptr;

  VkDescriptorSetLayout m_dsLayout = VK_NULL_HANDLE;
  VkDescriptorPool m_dsPool = VK_NULL_HANDLE;
  VkDescriptorSet m_set = VK_NULL_HANDLE;
  VkPipelineLayout m_computeLayout = VK_NULL_HANDLE;
  VkPipelineLayout m_particleLayout = VK_NULL_HANDLE;
  VkPipelineLayout m_bhLayout = VK_NULL_HANDLE;
  VkPipeline m_computePipe = VK_NULL_HANDLE;
  VkPipeline m_particlePipe = VK_NULL_HANDLE;
  VkPipeline m_bhPipe = VK_NULL_HANDLE;

  uint32_t m_count = 0;
};