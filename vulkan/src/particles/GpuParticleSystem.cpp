#include "particles/GpuParticleSystem.h"
#include "engine/Engine.h"
#include <cstdio>
#include <cstring>
#include <vector>
#include <fstream>
#include <windows.h>

static std::vector<char> readFile(const std::string& path){
  std::ifstream f(path, std::ios::binary);
  return std::vector<char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
static std::string exeDir(){
  char buf[MAX_PATH];
  GetModuleFileNameA(nullptr, buf, MAX_PATH);
  std::string s(buf);
  auto pos = s.find_last_of("\\/");
  return (pos == std::string::npos) ? std::string() : s.substr(0, pos);
}
static std::string shaderPath(const char* rel){ return exeDir() + "/shaders/" + rel; }

bool GpuParticleSystem::init(Engine& eng, uint32_t count){
  m_eng = &eng;
  m_device = eng.device();
  m_vma = eng.vma();
  m_count = count;

  // particle SSBO (GPU only)
  {
    VkBufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = (size_t)count * sizeof(Particle);
    bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    VmaAllocationCreateInfo ai{};
    ai.usage = VMA_MEMORY_USAGE_GPU_ONLY;
    if (vmaCreateBuffer(m_vma, &bi, &ai, &m_particleBuf, &m_particleAlloc, nullptr) != VK_SUCCESS) return false;
  }
  // black-hole SSBO (host visible, mapped)
  {
    VkBufferCreateInfo bi{};
    bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    bi.size = 16 * sizeof(BlackHole);
    bi.usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
    VmaAllocationCreateInfo ai{};
    ai.usage = VMA_MEMORY_USAGE_CPU_ONLY;
    if (vmaCreateBuffer(m_vma, &bi, &ai, &m_bhBuf, &m_bhAlloc, nullptr) != VK_SUCCESS) return false;
    vmaMapMemory(m_vma, m_bhAlloc, &m_bhMapped);
    std::memset(m_bhMapped, 0, 16 * sizeof(BlackHole));
  }

  if (!createDescriptorSetLayout()) return false;

  // descriptor pool + set
  {
    VkDescriptorPoolSize sizes[2] = {
      { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 },
      { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 },
    };
    VkDescriptorPoolCreateInfo pi{};
    pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    pi.maxSets = 1;
    pi.poolSizeCount = 2;
    pi.pPoolSizes = sizes;
    if (vkCreateDescriptorPool(m_device, &pi, nullptr, &m_dsPool) != VK_SUCCESS) return false;
    VkDescriptorSetAllocateInfo ai{};
    ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
    ai.descriptorPool = m_dsPool;
    ai.descriptorSetCount = 1;
    ai.pSetLayouts = &m_dsLayout;
    if (vkAllocateDescriptorSets(m_device, &ai, &m_set) != VK_SUCCESS) return false;
    VkDescriptorBufferInfo pbi{ m_particleBuf, 0, VK_WHOLE_SIZE };
    VkDescriptorBufferInfo bbi{ m_bhBuf, 0, VK_WHOLE_SIZE };
    VkWriteDescriptorSet writes[2] = {};
    writes[0].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
    writes[0].dstSet = m_set; writes[0].dstBinding = 0;
    writes[0].descriptorCount = 1; writes[0].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
    writes[0].pBufferInfo = &pbi;
    writes[1] = writes[0];
    writes[1].dstBinding = 1; writes[1].pBufferInfo = &bbi;
    vkUpdateDescriptorSets(m_device, 2, writes, 0, nullptr);
  }

  // pipeline layouts
  {
    VkPushConstantRange cr[3];
    // compute layout
    VkPushConstantRange ccr{ VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ComputePush) };
    VkPipelineLayoutCreateInfo lci{};
    lci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    lci.setLayoutCount = 1; lci.pSetLayouts = &m_dsLayout;
    lci.pushConstantRangeCount = 1; lci.pPushConstantRanges = &ccr;
    vkCreatePipelineLayout(m_device, &lci, nullptr, &m_computeLayout);
    // particle layout (vert + frag push)
    VkPushConstantRange vcr{ VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(ParticleVertPush) };
    VkPushConstantRange fcr{ VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ParticleFragPush) };
    cr[0] = vcr; cr[1] = fcr;
    lci.pushConstantRangeCount = 2; lci.pPushConstantRanges = cr;
    vkCreatePipelineLayout(m_device, &lci, nullptr, &m_particleLayout);
    // bh layout
    VkPushConstantRange bcr{ VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(BhPush) };
    lci.pushConstantRangeCount = 1; lci.pPushConstantRanges = &bcr;
    vkCreatePipelineLayout(m_device, &lci, nullptr, &m_bhLayout);
  }

  if (!createPipelines()) return false;
  return true;
}

bool GpuParticleSystem::createDescriptorSetLayout(){
  VkDescriptorType b[2] = { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER };
  VkDescriptorSetLayoutBinding lay[2] = {};
  lay[0].binding = 0; lay[0].descriptorType = b[0]; lay[0].descriptorCount = 1; lay[0].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT;
  lay[1].binding = 1; lay[1].descriptorType = b[1]; lay[1].descriptorCount = 1; lay[1].stageFlags = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_VERTEX_BIT;
  VkDescriptorSetLayoutCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  ci.bindingCount = 2; ci.pBindings = lay;
  return vkCreateDescriptorSetLayout(m_device, &ci, nullptr, &m_dsLayout) == VK_SUCCESS;
}
static VkShaderModule loadModule(VkDevice d, const char* rel){
  auto data = readFile(shaderPath(rel));
  if (data.empty()){ fprintf(stderr, "[particles] missing shader %s\n", rel); return VK_NULL_HANDLE; }
  VkShaderModuleCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  ci.codeSize = data.size();
  ci.pCode = reinterpret_cast<const uint32_t*>(data.data());
  VkShaderModule m = VK_NULL_HANDLE;
  if (vkCreateShaderModule(d, &ci, nullptr, &m) != VK_SUCCESS) return VK_NULL_HANDLE;
  return m;
}

bool GpuParticleSystem::createPipelines(){
  const VkFormat trailFmt = VK_FORMAT_R16G16B16A16_SFLOAT;

  // compute pipeline
  {
    VkShaderModule mod = loadModule(m_device, "particles/particle.comp.spv");
    if (!mod) return false;
    VkPipelineShaderStageCreateInfo stage{};
    stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stage.stage = VK_SHADER_STAGE_COMPUTE_BIT; stage.module = mod; stage.pName = "main";
    VkComputePipelineCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO;
    ci.stage = stage; ci.layout = m_computeLayout;
    if (vkCreateComputePipelines(m_device, VK_NULL_HANDLE, 1, &ci, nullptr, &m_computePipe) != VK_SUCCESS){ vkDestroyShaderModule(m_device, mod, nullptr); return false; }
    vkDestroyShaderModule(m_device, mod, nullptr);
  }

  VkPipelineDynamicStateCreateInfo dyn{};
  dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  VkDynamicState ds[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
  dyn.dynamicStateCount = 2; dyn.pDynamicStates = ds;

  VkPipelineVertexInputStateCreateInfo vin{};
  vin.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO; // empty: read SSBO by gl_VertexIndex
  VkPipelineInputAssemblyStateCreateInfo ia{};
  ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;

  // particle graphics pipeline (point list, additive)
  {
    VkShaderModule v = loadModule(m_device, "particles/particle.vert.spv");
    VkShaderModule f = loadModule(m_device, "particles/particle.frag.spv");
    if (!v || !f) return false;
    VkPipelineShaderStageCreateInfo stages[2] = {};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = v; stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = f; stages[1].pName = "main";
    ia.topology = VK_PRIMITIVE_TOPOLOGY_POINT_LIST;

    VkPipelineColorBlendAttachmentState blend{};
    blend.colorWriteMask = 0xF;
    blend.blendEnable = VK_TRUE;
    blend.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.colorBlendOp = VK_BLEND_OP_ADD;
    blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.alphaBlendOp = VK_BLEND_OP_ADD;
    VkPipelineColorBlendStateCreateInfo cbi{};
    cbi.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cbi.attachmentCount = 1; cbi.pAttachments = &blend;

    VkFormat fmt = trailFmt;
    VkPipelineRenderingCreateInfo ri{};
    ri.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &fmt;

    VkGraphicsPipelineCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    ci.pNext = &ri;
    ci.stageCount = 2; ci.pStages = stages;
    ci.pVertexInputState = &vin; ci.pInputAssemblyState = &ia;
    ci.pDynamicState = &dyn; ci.pColorBlendState = &cbi;
    ci.layout = m_particleLayout;
    if (vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &ci, nullptr, &m_particlePipe) != VK_SUCCESS) return false;
    vkDestroyShaderModule(m_device, v, nullptr); vkDestroyShaderModule(m_device, f, nullptr);
  }
  // black-hole billboard pipeline (triangle list, alpha blend)
  {
    VkShaderModule v = loadModule(m_device, "particles/bh.vert.spv");
    VkShaderModule f = loadModule(m_device, "particles/bh.frag.spv");
    if (!v || !f) return false;
    VkPipelineShaderStageCreateInfo stages[2] = {};
    stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = v; stages[0].pName = "main";
    stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
    stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = f; stages[1].pName = "main";
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;

    VkPipelineColorBlendAttachmentState blend{};
    blend.colorWriteMask = 0xF;
    blend.blendEnable = VK_TRUE;
    blend.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
    blend.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.colorBlendOp = VK_BLEND_OP_ADD;
    blend.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
    blend.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    blend.alphaBlendOp = VK_BLEND_OP_ADD;
    VkPipelineColorBlendStateCreateInfo cbi{};
    cbi.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    cbi.attachmentCount = 1; cbi.pAttachments = &blend;

    VkFormat fmt = trailFmt;
    VkPipelineRenderingCreateInfo ri{};
    ri.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
    ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &fmt;

    VkGraphicsPipelineCreateInfo ci{};
    ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    ci.pNext = &ri;
    ci.stageCount = 2; ci.pStages = stages;
    ci.pVertexInputState = &vin; ci.pInputAssemblyState = &ia;
    ci.pDynamicState = &dyn; ci.pColorBlendState = &cbi;
    ci.layout = m_bhLayout;
    if (vkCreateGraphicsPipelines(m_device, VK_NULL_HANDLE, 1, &ci, nullptr, &m_bhPipe) != VK_SUCCESS) return false;
    vkDestroyShaderModule(m_device, v, nullptr); vkDestroyShaderModule(m_device, f, nullptr);
  }
  return true;
}

void GpuParticleSystem::destroyPipelines(){}

void GpuParticleSystem::destroy(){
  if (m_device == VK_NULL_HANDLE) return;
  if (m_computePipe) vkDestroyPipeline(m_device, m_computePipe, nullptr);
  if (m_particlePipe) vkDestroyPipeline(m_device, m_particlePipe, nullptr);
  if (m_bhPipe) vkDestroyPipeline(m_device, m_bhPipe, nullptr);
  if (m_computeLayout) vkDestroyPipelineLayout(m_device, m_computeLayout, nullptr);
  if (m_particleLayout) vkDestroyPipelineLayout(m_device, m_particleLayout, nullptr);
  if (m_bhLayout) vkDestroyPipelineLayout(m_device, m_bhLayout, nullptr);
  if (m_dsPool) vkDestroyDescriptorPool(m_device, m_dsPool, nullptr);
  if (m_dsLayout) vkDestroyDescriptorSetLayout(m_device, m_dsLayout, nullptr);
  if (m_bhMapped && m_bhAlloc) vmaUnmapMemory(m_vma, m_bhAlloc);
  if (m_particleBuf) vmaDestroyBuffer(m_vma, m_particleBuf, m_particleAlloc);
  if (m_bhBuf) vmaDestroyBuffer(m_vma, m_bhBuf, m_bhAlloc);
  m_device = VK_NULL_HANDLE;
}
void GpuParticleSystem::dispatchCompute(VkCommandBuffer cmd, const ParticleParams& p){
  ComputePush pc{};
  pc.rayOrigin = glm::vec4(p.rayOrigin, 0);
  pc.rayDir = glm::vec4(p.rayDir, 0);
  pc.p0 = glm::vec4(p.dt, p.time, p.gravity, p.turbulence);
  pc.p1 = glm::vec4(p.damping, p.maxSpeed, p.mouseForce, p.mouseRadius);
  pc.p2 = glm::vec4(p.bound, p.bass, p.mid, p.high);
  pc.p3 = glm::vec4(p.react, (float)p.mouseMode, (float)p.bhCount, 0);
  pc.count = p.count;

  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m_computePipe);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_COMPUTE, m_computeLayout, 0, 1, &m_set, 0, nullptr);
  vkCmdPushConstants(cmd, m_computeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(ComputePush), &pc);
  vkCmdDispatch(cmd, (p.count + 255) / 256, 1, 1);

  // barrier: compute write -> vertex read of the particle SSBO (synchronization2)
  VkBufferMemoryBarrier2 bb{};
  bb.sType = VK_STRUCTURE_TYPE_BUFFER_MEMORY_BARRIER_2;
  bb.srcStageMask = VK_PIPELINE_STAGE_COMPUTE_SHADER_BIT;
  bb.srcAccessMask = VK_ACCESS_SHADER_WRITE_BIT;
  bb.dstStageMask = VK_PIPELINE_STAGE_VERTEX_SHADER_BIT;
  bb.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
  bb.buffer = m_particleBuf;
  bb.offset = 0; bb.size = VK_WHOLE_SIZE;
  VkDependencyInfo di{};
  di.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
  di.bufferMemoryBarrierCount = 1; di.pBufferMemoryBarriers = &bb;
  vkCmdPipelineBarrier2(cmd, &di);
}

void GpuParticleSystem::recordDraw(VkCommandBuffer cmd, const ParticleParams& p,
                                  const glm::mat4& view, const glm::mat4& proj,
                                  VkImageView target, uint32_t w, uint32_t h){
  VkRenderingAttachmentInfo color{};
  color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  color.imageView = target;
  color.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD;
  color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;

  VkRenderingInfo ri{};
  ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  ri.renderArea = { {0,0}, {w,h} };
  ri.layerCount = 1;
  ri.colorAttachmentCount = 1; ri.pColorAttachments = &color;

  vkCmdBeginRendering(cmd, &ri);
  {
    VkViewport vp{ 0,0,(float)w,(float)h,0,1 };
    VkRect2D sc{ {0,0}, {w,h} };
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_particlePipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_particleLayout, 0, 1, &m_set, 0, nullptr);
    ParticleVertPush vpc{ view, proj, p.pointSize, p.bass, p.react, 0 };
    vkCmdPushConstants(cmd, m_particleLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(ParticleVertPush), &vpc);
    ParticleFragPush fpc{ p.brightness, p.maxSpeed, p.palette, p.high, p.react };
    vkCmdPushConstants(cmd, m_particleLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(ParticleFragPush), &fpc);
    vkCmdDraw(cmd, p.count, 1, 0, 0);
  }
  vkCmdEndRendering(cmd);
}
void GpuParticleSystem::recordBlackHoles(VkCommandBuffer cmd, const ParticleParams& p,
                                         const glm::mat4& view, const glm::mat4& proj,
                                         const std::vector<BlackHole>& bhs, int sel, int hover,
                                         VkImageView target, uint32_t w, uint32_t h){
  if (bhs.empty()) return;
  VkRenderingAttachmentInfo color{};
  color.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  color.imageView = target; color.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
  color.loadOp = VK_ATTACHMENT_LOAD_OP_LOAD; color.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  VkRenderingInfo ri{};
  ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  ri.renderArea = { {0,0}, {w,h} }; ri.layerCount = 1;
  ri.colorAttachmentCount = 1; ri.pColorAttachments = &color;

  vkCmdBeginRendering(cmd, &ri);
  {
    VkViewport vp{ 0,0,(float)w,(float)h,0,1 };
    VkRect2D sc{ {0,0}, {w,h} };
    vkCmdSetViewport(cmd, 0, 1, &vp);
    vkCmdSetScissor(cmd, 0, 1, &sc);
    vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_bhPipe);
    vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_bhLayout, 0, 1, &m_set, 0, nullptr);
    glm::vec3 camRight(view[0][0], view[1][0], view[2][0]);
    glm::vec3 camUp(view[0][1], view[1][1], view[2][1]);
    for (size_t i = 0; i < bhs.size(); i++){
      const BlackHole& bh = bhs[i];
      if (bh.colorAndFlags.w == 0.0f) continue;
      float size = (2.0f + bh.posAndMass.w * 0.55f) * (1.0f + p.react * p.bass * 0.35f);
      BhPush pc{};
      pc.center = glm::vec4(bh.posAndMass.x, bh.posAndMass.y, bh.posAndMass.z, size);
      pc.right = glm::vec4(camRight, 0);
      pc.up = glm::vec4(camUp, 0);
      pc.color = glm::vec4(bh.colorAndFlags.x, bh.colorAndFlags.y, bh.colorAndFlags.z, bh.spin);
      pc.misc = glm::vec4(p.time, p.react, p.bass, (i == (size_t)sel || i == (size_t)hover) ? 1.0f : 0.0f);
      pc.view = view; pc.proj = proj;
      vkCmdPushConstants(cmd, m_bhLayout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(BhPush), &pc);
      vkCmdDraw(cmd, 6, 1, 0, 0);
    }
  }
  vkCmdEndRendering(cmd);
}

void GpuParticleSystem::uploadParticles(const Particle* data, uint32_t count){
  VkBufferCreateInfo bi{};
  bi.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
  bi.size = (size_t)count * sizeof(Particle);
  bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
  VmaAllocationCreateInfo ai{};
  ai.usage = VMA_MEMORY_USAGE_AUTO;
  ai.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
  VkBuffer staging = VK_NULL_HANDLE; VmaAllocation sa = VK_NULL_HANDLE; VmaAllocationInfo info{};
  if (vmaCreateBuffer(m_vma, &bi, &ai, &staging, &sa, &info) != VK_SUCCESS) return;
  std::memcpy(info.pMappedData, data, (size_t)count * sizeof(Particle));
  VkCommandBuffer cb = m_eng->beginSingleTime();
  VkBufferCopy copy{ 0, 0, (size_t)count * sizeof(Particle) };
  vkCmdCopyBuffer(cb, staging, m_particleBuf, 1, &copy);
  m_eng->endSingleTime(cb);
  vmaDestroyBuffer(m_vma, staging, sa);
}

void GpuParticleSystem::updateBlackHoles(const std::vector<BlackHole>& bhs){
  if (!m_bhMapped) return;
  std::memset(m_bhMapped, 0, 16 * sizeof(BlackHole));
  size_t n = std::min<size_t>(bhs.size(), 16);
  std::memcpy(m_bhMapped, bhs.data(), n * sizeof(BlackHole));
}