#include "engine/Renderer.h"
#include "engine/Engine.h"
#include <cstdio>
#include <vector>
#include <fstream>
#include <algorithm>
#include <windows.h>

static std::vector<char> readFile(const std::string& path){
  std::ifstream f(path, std::ios::binary);
  return std::vector<char>((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
}
static std::string exeDir(){
  char buf[MAX_PATH]; GetModuleFileNameA(nullptr, buf, MAX_PATH);
  std::string s(buf); auto p = s.find_last_of("\\/");
  return (p == std::string::npos) ? std::string() : s.substr(0, p);
}
static std::string shaderPath(const char* rel){ return exeDir() + "/shaders/" + rel; }
static VkShaderModule loadModule(VkDevice d, const char* rel){
  auto data = readFile(shaderPath(rel));
  if (data.empty()) return VK_NULL_HANDLE;
  VkShaderModuleCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO;
  ci.codeSize = data.size(); ci.pCode = reinterpret_cast<const uint32_t*>(data.data());
  VkShaderModule m = VK_NULL_HANDLE;
  if (vkCreateShaderModule(d, &ci, nullptr, &m) != VK_SUCCESS) return VK_NULL_HANDLE;
  return m;
}

bool Renderer::init(Engine& eng){
  fprintf(stderr, "[renderer] init start\n"); fflush(stderr);
  m_eng = &eng; m_device = eng.device(); m_vma = eng.vma();
  fprintf(stderr, "[renderer] device=%p vma=%p\n", (void*)m_device, (void*)m_vma); fflush(stderr);
  fprintf(stderr, "[renderer] createDescriptorResources\n"); fflush(stderr);
  if (!createDescriptorResources()) return false;
  fprintf(stderr, "[renderer] createPipelines\n"); fflush(stderr);
  if (!createPipelines()) return false;
  fprintf(stderr, "[renderer] init done\n"); fflush(stderr);
  return true;
}

bool Renderer::createDescriptorResources(){
  fprintf(stderr, "[desc] createDescriptorResources start\n"); fflush(stderr);
  VkDescriptorSetLayoutBinding b[2] = {};
  b[0].binding = 0; b[0].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b[0].descriptorCount = 1; b[0].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
  b[1].binding = 1; b[1].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; b[1].descriptorCount = 1; b[1].stageFlags = VK_SHADER_STAGE_FRAGMENT_BIT;
  VkDescriptorSetLayoutCreateInfo lci{};
  lci.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO;
  lci.bindingCount = 2; lci.pBindings = b;
  VkResult r1 = vkCreateDescriptorSetLayout(m_device, &lci, nullptr, &m_dsLayout);
  fprintf(stderr, "[desc] createDescriptorSetLayout: %d\n", (int)r1); fflush(stderr);
  if (r1 != VK_SUCCESS) return false;

  VkDescriptorPoolSize sz{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 16 };
  VkDescriptorPoolCreateInfo pi{};
  pi.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
  pi.maxSets = 10; pi.poolSizeCount = 1; pi.pPoolSizes = &sz;
  VkResult r2 = vkCreateDescriptorPool(m_device, &pi, nullptr, &m_dsPool);
  fprintf(stderr, "[desc] createDescriptorPool: %d\n", (int)r2); fflush(stderr);
  if (r2 != VK_SUCCESS) return false;

  VkDescriptorSetAllocateInfo ai{};
  ai.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO;
  ai.descriptorPool = m_dsPool; ai.descriptorSetCount = 1; ai.pSetLayouts = &m_dsLayout;
  VkResult r3 = vkAllocateDescriptorSets(m_device, &ai, m_sets);
  fprintf(stderr, "[desc] allocateDescriptorSets: %d\n", (int)r3); fflush(stderr);
  if (r3 != VK_SUCCESS) return false;
  
  // Allocate remaining sets one by one
  for (int i = 1; i < 5; i++){
    VkResult r = vkAllocateDescriptorSets(m_device, &ai, &m_sets[i]);
    fprintf(stderr, "[desc] allocateDescriptorSet[%d]: %d\n", i, (int)r); fflush(stderr);
    if (r != VK_SUCCESS) return false;
  }
  return true;
}

bool Renderer::createImage(uint32_t w, uint32_t h, VkImageUsageFlags usage, VkImage& img, VmaAllocation& alloc, VkImageView& view){
  VkImageCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
  ci.imageType = VK_IMAGE_TYPE_2D;
  ci.format = VK_FORMAT_R16G16B16A16_SFLOAT;
  ci.extent = { w, h, 1 };
  ci.mipLevels = 1; ci.arrayLayers = 1;
  ci.samples = VK_SAMPLE_COUNT_1_BIT;
  ci.tiling = VK_IMAGE_TILING_OPTIMAL;
  ci.usage = usage;
  ci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
  VmaAllocationCreateInfo ai{};
  ai.usage = VMA_MEMORY_USAGE_GPU_ONLY;
  if (vmaCreateImage(m_vma, &ci, &ai, &img, &alloc, nullptr) != VK_SUCCESS) return false;
  VkImageViewCreateInfo vi{};
  vi.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
  vi.image = img; vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
  vi.format = VK_FORMAT_R16G16B16A16_SFLOAT;
  vi.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
  if (vkCreateImageView(m_device, &vi, nullptr, &view) != VK_SUCCESS) return false;
  return true;
}

void Renderer::destroyImages(){
  for (int i = 0; i < 2; i++){
    if (m_trailViews[i]) vkDestroyImageView(m_device, m_trailViews[i], nullptr); m_trailViews[i] = VK_NULL_HANDLE;
    if (m_trail[i]) vmaDestroyImage(m_vma, m_trail[i], m_trailAlloc[i]); m_trail[i] = VK_NULL_HANDLE;
    if (m_bloomViews[i]) vkDestroyImageView(m_device, m_bloomViews[i], nullptr); m_bloomViews[i] = VK_NULL_HANDLE;
    if (m_bloom[i]) vmaDestroyImage(m_vma, m_bloom[i], m_bloomAlloc[i]); m_bloom[i] = VK_NULL_HANDLE;
  }
}

void Renderer::resize(uint32_t w, uint32_t h){
  if (w == 0 || h == 0 || (w == m_w && h == m_h)) return;
  m_eng->waitIdle();
  destroyImages();
  m_w = w; m_h = h;
  uint32_t hw = std::max(1u, w / 2), hh = std::max(1u, h / 2);
  VkImageUsageFlags u = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
  for (int i = 0; i < 2; i++) createImage(w, h, u, m_trail[i], m_trailAlloc[i], m_trailViews[i]);
  for (int i = 0; i < 2; i++) createImage(hw, hh, u, m_bloom[i], m_bloomAlloc[i], m_bloomViews[i]);
}
static bool makePipe(VkDevice d, VkPipelineLayout layout, VkRenderPass renderPass, const char* fragRel, VkFormat fmt, VkPipeline* out){
  fprintf(stderr, "[pipe] loading %s\n", fragRel); fflush(stderr);
  VkShaderModule v = loadModule(d, "post/fullscreen.vert.spv");
  VkShaderModule f = loadModule(d, fragRel);
  fprintf(stderr, "[pipe] vert=%p frag=%p\n", (void*)v, (void*)f); fflush(stderr);
  if (!v || !f) return false;
  VkPipelineShaderStageCreateInfo stages[2] = {};
  stages[0].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[0].stage = VK_SHADER_STAGE_VERTEX_BIT; stages[0].module = v; stages[0].pName = "main";
  stages[1].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
  stages[1].stage = VK_SHADER_STAGE_FRAGMENT_BIT; stages[1].module = f; stages[1].pName = "main";
  VkPipelineVertexInputStateCreateInfo vin{}; vin.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
  VkPipelineInputAssemblyStateCreateInfo ia{}; ia.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
  ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
  VkPipelineDynamicStateCreateInfo dyn{}; dyn.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
  VkDynamicState ds[2] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
  dyn.dynamicStateCount = 2; dyn.pDynamicStates = ds;
  
  // When using dynamic viewport/scissor, pViewports/pScissors must be VK_NULL_HANDLE
  VkPipelineViewportStateCreateInfo vpc{}; vpc.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
  vpc.viewportCount = 1; vpc.pViewports = nullptr;
  vpc.scissorCount = 1; vpc.pScissors = nullptr;
  
  VkFormat cf = fmt;
  VkPipelineRenderingCreateInfo ri{}; ri.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
  ri.colorAttachmentCount = 1; ri.pColorAttachmentFormats = &cf;
  
  VkGraphicsPipelineCreateInfo ci{};
  ci.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO; ci.pNext = &ri;
  ci.stageCount = 2; ci.pStages = stages; ci.pVertexInputState = &vin; ci.pInputAssemblyState = &ia;
  ci.pViewportState = &vpc;
  ci.pDynamicState = &dyn; ci.layout = layout;
  fprintf(stderr, "[pipe] creating pipeline\n"); fflush(stderr);
  VkResult r = vkCreateGraphicsPipelines(d, VK_NULL_HANDLE, 1, &ci, nullptr, out);
  fprintf(stderr, "[pipe] result=%d\n", (int)r); fflush(stderr);
  vkDestroyShaderModule(d, v, nullptr); vkDestroyShaderModule(d, f, nullptr);
  return r == VK_SUCCESS;
}

bool Renderer::createPipelines(){
  VkPushConstantRange pcr{ VK_SHADER_STAGE_FRAGMENT_BIT, 0, 32 };
  VkPipelineLayoutCreateInfo lci{};
  lci.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
  lci.setLayoutCount = 1; lci.pSetLayouts = &m_dsLayout;
  lci.pushConstantRangeCount = 1; lci.pPushConstantRanges = &pcr;
  if (vkCreatePipelineLayout(m_device, &lci, nullptr, &m_pipeLayout) != VK_SUCCESS) return false;

  VkSamplerCreateInfo si{};
  si.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO;
  si.magFilter = VK_FILTER_LINEAR; si.minFilter = VK_FILTER_LINEAR;
  si.addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE; si.addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
  if (vkCreateSampler(m_device, &si, nullptr, &m_sampler) != VK_SUCCESS) return false;

  VkFormat hdr = VK_FORMAT_R16G16B16A16_SFLOAT;
  VkFormat scr = VK_FORMAT_B8G8R8A8_UNORM;
  if (!makePipe(m_device, m_pipeLayout, VK_NULL_HANDLE, "post/decay.frag.spv", hdr, &m_decayPipe)) return false;
  if (!makePipe(m_device, m_pipeLayout, VK_NULL_HANDLE, "post/bright.frag.spv", hdr, &m_brightPipe)) return false;
  if (!makePipe(m_device, m_pipeLayout, VK_NULL_HANDLE, "post/blur.frag.spv", hdr, &m_blurPipe)) return false;
  if (!makePipe(m_device, m_pipeLayout, VK_NULL_HANDLE, "post/composite.frag.spv", scr, &m_compositePipe)) return false;
  return true;
}

void Renderer::destroyPipelines(){}

void Renderer::destroy(){
  if (m_device == VK_NULL_HANDLE) return;
  destroyImages();
  destroyPipelines();
  if (m_decayPipe) vkDestroyPipeline(m_device, m_decayPipe, nullptr);
  if (m_brightPipe) vkDestroyPipeline(m_device, m_brightPipe, nullptr);
  if (m_blurPipe) vkDestroyPipeline(m_device, m_blurPipe, nullptr);
  if (m_compositePipe) vkDestroyPipeline(m_device, m_compositePipe, nullptr);
  if (m_sampler) vkDestroySampler(m_device, m_sampler, nullptr);
  if (m_pipeLayout) vkDestroyPipelineLayout(m_device, m_pipeLayout, nullptr);
  if (m_dsPool) vkDestroyDescriptorPool(m_device, m_dsPool, nullptr);
  if (m_dsLayout) vkDestroyDescriptorSetLayout(m_device, m_dsLayout, nullptr);
  m_device = VK_NULL_HANDLE;
}
static void updateSet(VkDevice d, VkDescriptorSet set, uint32_t binding, VkImageView view, VkSampler s){
  fprintf(stderr, "[updateSet] set=%p view=%p sampler=%p\n", (void*)set, (void*)view, (void*)s); fflush(stderr);
  VkDescriptorImageInfo ii{ s, view, VK_IMAGE_LAYOUT_GENERAL };
  VkWriteDescriptorSet w{};
  w.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
  w.dstSet = set; w.dstBinding = binding; w.descriptorCount = 1;
  w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER; w.pImageInfo = &ii;
  fprintf(stderr, "[updateSet] calling vkUpdateDescriptorSets\n"); fflush(stderr);
  vkUpdateDescriptorSets(d, 1, &w, 0, nullptr);
  fprintf(stderr, "[updateSet] done\n"); fflush(stderr);
}

static void beginPass(VkCommandBuffer cmd, VkImageView dst, uint32_t w, uint32_t h, VkAttachmentLoadOp load){
  fprintf(stderr, "[beginPass] start cmd=%p dst=%p %ux%u\n", (void*)cmd, (void*)dst, w, h); fflush(stderr);
  VkRenderingAttachmentInfo c{};
  c.sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
  c.imageView = dst; c.imageLayout = VK_IMAGE_LAYOUT_GENERAL;
  c.loadOp = load; c.storeOp = VK_ATTACHMENT_STORE_OP_STORE;
  VkRenderingInfo ri{};
  ri.sType = VK_STRUCTURE_TYPE_RENDERING_INFO;
  ri.renderArea = { {0,0}, {w,h} }; ri.layerCount = 1;
  ri.colorAttachmentCount = 1; ri.pColorAttachments = &c;
  fprintf(stderr, "[beginPass] calling vkCmdBeginRendering\n"); fflush(stderr);
  vkCmdBeginRendering(cmd, &ri);
  fprintf(stderr, "[beginPass] vkCmdBeginRendering done\n"); fflush(stderr);
  VkViewport vp{ 0,0,(float)w,(float)h,0,1 };
  VkRect2D sc{ {0,0}, {w,h} };
  vkCmdSetViewport(cmd, 0, 1, &vp);
  vkCmdSetScissor(cmd, 0, 1, &sc);
  fprintf(stderr, "[beginPass] done\n"); fflush(stderr);
}

void Renderer::recordDecay(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float decay){
  fprintf(stderr, "[decay] start\n"); fflush(stderr);
  // Diagnostic: is vkCmdBeginRendering dispatchable via GetDeviceProcAddr?
  PFN_vkCmdBeginRendering pfnGet = (PFN_vkCmdBeginRendering)vkGetDeviceProcAddr(m_device, "vkCmdBeginRendering");
  fprintf(stderr, "[decay] GetDeviceProcAddr(vkCmdBeginRendering)=%p\n", (void*)pfnGet); fflush(stderr);
  fprintf(stderr, "[decay] GetDeviceProcAddr(vkCmdDraw)=%p\n", (void*)vkGetDeviceProcAddr(m_device, "vkCmdDraw")); fflush(stderr);
  fprintf(stderr, "[decay] GetDeviceProcAddr(vkCmdBindPipeline)=%p\n", (void*)vkGetDeviceProcAddr(m_device, "vkCmdBindPipeline")); fflush(stderr);
  fprintf(stderr, "[decay] GetDeviceProcAddr(vkCreateGraphicsPipelines)=%p\n", (void*)vkGetDeviceProcAddr(m_device, "vkCreateGraphicsPipelines")); fflush(stderr);
  fprintf(stderr, "[decay] GetDeviceProcAddr(vkCmdBeginRenderPass)=%p\n", (void*)vkGetDeviceProcAddr(m_device, "vkCmdBeginRenderPass")); fflush(stderr);
  fprintf(stderr, "[decay] direct-linked vkCmdBeginRendering=%p\n", (void*)&vkCmdBeginRendering); fflush(stderr);
  updateSet(m_device, m_sets[0], 0, src, m_sampler);
  fprintf(stderr, "[decay] updateSet done\n"); fflush(stderr);
  beginPass(cmd, dst, m_w, m_h, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
  fprintf(stderr, "[decay] beginPass done\n"); fflush(stderr);
  fprintf(stderr, "[decay] m_decayPipe=%p\n", (void*)m_decayPipe); fflush(stderr);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_decayPipe);
  fprintf(stderr, "[decay] bindPipeline done\n"); fflush(stderr);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeLayout, 0, 1, &m_sets[0], 0, nullptr);
  fprintf(stderr, "[decay] bindDescriptorSets done\n"); fflush(stderr);
  vkCmdPushConstants(cmd, m_pipeLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float), &decay);
  fprintf(stderr, "[decay] pushConstants done\n"); fflush(stderr);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  fprintf(stderr, "[decay] draw done\n"); fflush(stderr);
  vkCmdEndRendering(cmd);
  fprintf(stderr, "[decay] endRendering done\n"); fflush(stderr);
}

void Renderer::recordBright(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float threshold){
  uint32_t hw = std::max(1u, m_w/2), hh = std::max(1u, m_h/2);
  updateSet(m_device, m_sets[1], 0, src, m_sampler);
  beginPass(cmd, dst, hw, hh, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_brightPipe);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeLayout, 0, 1, &m_sets[1], 0, nullptr);
  vkCmdPushConstants(cmd, m_pipeLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(float), &threshold);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRendering(cmd);
}

void Renderer::recordBlur(VkCommandBuffer cmd, VkImageView src, VkImageView dst, float dx, float dy){
  uint32_t hw = std::max(1u, m_w/2), hh = std::max(1u, m_h/2);
  updateSet(m_device, m_sets[2], 0, src, m_sampler);
  beginPass(cmd, dst, hw, hh, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_blurPipe);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeLayout, 0, 1, &m_sets[2], 0, nullptr);
  float dir[2] = { dx, dy };
  vkCmdPushConstants(cmd, m_pipeLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(dir), dir);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRendering(cmd);
}

void Renderer::recordComposite(VkCommandBuffer cmd, VkImageView scene, VkImageView bloom,
                               float intensity, float exposure, float audioHigh, float audioReact,
                               VkImageView target){
  updateSet(m_device, m_sets[3], 0, scene, m_sampler);
  updateSet(m_device, m_sets[3], 1, bloom, m_sampler);
  beginPass(cmd, target, m_w, m_h, VK_ATTACHMENT_LOAD_OP_DONT_CARE);
  vkCmdBindPipeline(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_compositePipe);
  vkCmdBindDescriptorSets(cmd, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipeLayout, 0, 1, &m_sets[3], 0, nullptr);
  float pc[4] = { intensity, exposure, audioHigh, audioReact };
  vkCmdPushConstants(cmd, m_pipeLayout, VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(pc), pc);
  vkCmdDraw(cmd, 3, 1, 0, 0);
  vkCmdEndRendering(cmd);
}

void Renderer::clearBuffers(){
  // Clear trail and bloom buffers to zero using a one-shot command buffer
  VkCommandBuffer cb = m_eng->beginSingleTime();
  
  // Clear all trail images
  for (int i = 0; i < 2; i++){
    VkClearColorValue color{}; // zero
    VkImageSubresourceRange range{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    vkCmdClearColorImage(cb, m_trail[i], VK_IMAGE_LAYOUT_GENERAL, &color, 1, &range);
  }
  
  // Clear all bloom images
  for (int i = 0; i < 2; i++){
    VkClearColorValue color{}; // zero
    VkImageSubresourceRange range{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    vkCmdClearColorImage(cb, m_bloom[i], VK_IMAGE_LAYOUT_GENERAL, &color, 1, &range);
  }
  
  m_eng->endSingleTime(cb);
}