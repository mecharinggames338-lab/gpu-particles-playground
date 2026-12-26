#include "engine/Engine.h"
#include "engine/Renderer.h"
#include "engine/ImGuiLayer.h"
#include "particles/GpuParticleSystem.h"
#include "audio/Audio.h"
#include <imgui.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <cstdio>
#include <vector>
#include <random>
#include <cmath>

static void step(const char* s){ fprintf(stderr, "[step] %s\n", s); fflush(stderr); }

// Full barrier helper: ensures all previous commands complete and are visible
static void fullBarrier(VkCommandBuffer cmd){
  VkMemoryBarrier2 mb{};
  mb.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
  mb.srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  mb.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
  mb.dstStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
  mb.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
  VkDependencyInfo di{};
  di.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
  di.memoryBarrierCount = 1;
  di.pMemoryBarriers = &mb;
  vkCmdPipelineBarrier2(cmd, &di);
}

static Engine g_eng;
static Renderer g_renderer;
static GpuParticleSystem g_particles;
static ImGuiLayer g_imgui;

// Trail buffer ping-pong index (0 or 1)
static int trailIdx = 0;

static std::vector<Particle> makeParticles(uint32_t count, int preset){
  std::vector<Particle> p(count);
  std::mt19937 rng(42);
  std::uniform_real_distribution<float> u(-1, 1);
  std::uniform_real_distribution<float> u01(0, 1);
  for (uint32_t i = 0; i < count; i++){
    glm::vec3 pos(0), vel(0);
    if (preset == 0){ // galaxy disk
      float r = 20 + u01(rng) * 180;
      float a = u01(rng) * 6.28318f;
      pos = glm::vec3(cos(a) * r, u(rng) * 4, sin(a) * r);
      float v = 40 + 60 / (r * 0.05f + 1);
      vel = glm::vec3(-sin(a), 0, cos(a)) * v;
    } else if (preset == 1){ // sphere
      float th = u01(rng) * 6.28318f, ph = acos(u(rng));
      float r = 60 + u01(rng) * 40;
      pos = glm::vec3(sin(ph)*cos(th), cos(ph), sin(ph)*sin(th)) * r;
      vel = glm::vec3(u(rng), u(rng), u(rng)) * 10.0f;
    } else { // torus
      float a = u01(rng) * 6.28318f, b = u01(rng) * 6.28318f;
      float R = 120, rr = 30;
      pos = glm::vec3((R + rr*cos(b))*cos(a), rr*sin(b), (R + rr*cos(b))*sin(a));
      vel = glm::vec3(u(rng), u(rng), u(rng)) * 5.0f;
    }
    p[i] = Particle{ glm::vec4(pos, 1), glm::vec4(vel, 0) };
  }
  return p;
}

int main(){
  step("engine.init");
  if (!g_eng.init(1280, 720, "Vulkan GPU Particles - N-Body Black Holes")) return 1;
  step("renderer.init");
  g_renderer.init(g_eng);
  step("renderer.resize");
  g_renderer.resize(g_eng.extent().width, g_eng.extent().height);
  step("renderer.clearBuffers");
  g_renderer.clearBuffers();

  ParticleParams params;
  params.count = 1000000;
  step("particles.init");
  g_particles.init(g_eng, params.count);
  step("makeParticles");
  auto init = makeParticles(params.count, 0);
  step("uploadParticles");
  g_particles.uploadParticles(init.data(), params.count);

  step("imgui.init");
  if (!g_imgui.init(g_eng)) return 1;
  g_imgui.params = params;

  step("audio.init");
  audio::init();
  step("audio.startLoopback");
  audio::startLoopback();

  float camDist = 300.0f, camYaw = 0.5f, camPitch = 0.4f;
  float lastX = 0, lastY = 0; bool camDrag = false;
  float time = 0;

  int frameNo = 0;
  while (!glfwWindowShouldClose(g_eng.window())){
    glfwPollEvents();
    if (frameNo < 3){ fprintf(stderr, "[frame] %d\n", frameNo); fflush(stderr); frameNo++; }

    // camera orbit with right mouse drag
    double mx, my; glfwGetCursorPos(g_eng.window(), &mx, &my);
    if (glfwGetMouseButton(g_eng.window(), GLFW_MOUSE_BUTTON_RIGHT) == GLFW_PRESS){
      if (!camDrag){ camDrag = true; lastX = (float)mx; lastY = (float)my; }
      camYaw += (float)(mx - lastX) * 0.005f;
      camPitch = glm::clamp(camPitch + (float)(my - lastY) * 0.005f, -1.4f, 1.4f);
      lastX = (float)mx; lastY = (float)my;
    } else camDrag = false;

    glm::vec3 target(0);
    glm::vec3 eye = target + glm::vec3(cos(camPitch)*sin(camYaw), sin(camPitch), cos(camPitch)*cos(camYaw)) * camDist;
    float aspect = (float)g_renderer.width() / (float)g_renderer.height();
    glm::mat4 proj = glm::perspective(glm::radians(60.0f), aspect, 0.1f, 2000.0f);
    glm::mat4 view = glm::lookAt(eye, target, glm::vec3(0,1,0));

    // audio bands
    if (g_imgui.audioEnabled){
      auto bands = audio::update(g_imgui.audioGain);
      g_imgui.params.bass = bands.bass;
      g_imgui.params.mid = bands.mid;
      g_imgui.params.high = bands.high;
    }
    g_imgui.params.time = time;
    g_imgui.params.react = g_imgui.audioEnabled ? 1.0f : 0.0f;
    // mouse ray for particle interaction
    glm::vec3 fwd = glm::normalize(target - eye);
    glm::vec3 right = glm::normalize(glm::cross(fwd, glm::vec3(0,1,0)));
    glm::vec3 up = glm::cross(right, fwd);
    float ndcX = (float)mx / g_renderer.width() * 2.0f - 1.0f;
    float ndcY = 1.0f - (float)my / g_renderer.height() * 2.0f;
    float tanHalf = tan(glm::radians(30.0f));
    glm::vec3 ray = glm::normalize(fwd + right * ndcX * aspect * tanHalf + up * ndcY * tanHalf);
    g_imgui.params.rayOrigin = eye;
    g_imgui.params.rayDir = ray;
    g_particles.updateBlackHoles(g_imgui.blackHoles);
    time += g_imgui.params.dt;

    // frame
    uint32_t imgIdx = 0;
    fprintf(stderr, "[frame] acquiring image\n"); fflush(stderr);
    if (!g_eng.acquireNext(VK_NULL_HANDLE, &imgIdx)) continue;
    fprintf(stderr, "[frame] imgIdx=%u\n", imgIdx); fflush(stderr);

    // imgui frame (builds draw data)
    fprintf(stderr, "[frame] imgui.newFrame\n"); fflush(stderr);
    g_imgui.newFrame();
    fprintf(stderr, "[frame] imgui.drawPanel\n"); fflush(stderr);
    g_imgui.drawPanel();

    fprintf(stderr, "[frame] beginSingleTime\n"); fflush(stderr);
    VkCommandBuffer cb = g_eng.beginSingleTime();
    
    // Trail ping-pong: read from trailIdx, write to 1-trailIdx
    int srcTrail = trailIdx, dstTrail = 1 - trailIdx;
    
    fprintf(stderr, "[frame] recordDecay\n"); fflush(stderr);
    // trail decay: dst = src * decay
    g_renderer.recordDecay(cb, g_renderer.trailView(srcTrail), g_renderer.trailView(dstTrail), 0.92f);
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] dispatchCompute\n"); fflush(stderr);
    // compute + draw particles into dst trail
    g_particles.dispatchCompute(cb, g_imgui.params);
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordDraw\n"); fflush(stderr);
    g_particles.recordDraw(cb, g_imgui.params, view, proj, g_renderer.trailView(dstTrail), g_renderer.width(), g_renderer.height());
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordBlackHoles\n"); fflush(stderr);
    // black holes
    g_particles.recordBlackHoles(cb, g_imgui.params, view, proj, g_imgui.blackHoles, g_imgui.selectedBH, g_imgui.hoveredBH, g_renderer.trailView(dstTrail), g_renderer.width(), g_renderer.height());
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordBright\n"); fflush(stderr);
    // bloom
    g_renderer.recordBright(cb, g_renderer.trailView(dstTrail), g_renderer.bloomView(0), 0.6f);
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordBlur1\n"); fflush(stderr);
    g_renderer.recordBlur(cb, g_renderer.bloomView(0), g_renderer.bloomView(1), 1.0f/(g_renderer.width()/2), 0);
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordBlur2\n"); fflush(stderr);
    g_renderer.recordBlur(cb, g_renderer.bloomView(1), g_renderer.bloomView(0), 0, 1.0f/(g_renderer.height()/2));
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] recordComposite\n"); fflush(stderr);
    // composite to swapchain
    g_renderer.recordComposite(cb, g_renderer.trailView(dstTrail), g_renderer.bloomView(0), 1.2f, 1.0f, g_imgui.params.high, g_imgui.params.react, g_eng.swapchainViews()[imgIdx]);
    fullBarrier(cb);
    
    fprintf(stderr, "[frame] imgui.render\n"); fflush(stderr);
    // imgui overlay
    g_imgui.render(cb);
    fullBarrier(cb);
    
    // Transition swapchain image to PRESENT_SRC_KHR before presenting
    VkImageMemoryBarrier2 ib{};
    ib.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2;
    ib.srcStageMask = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    ib.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    ib.dstStageMask = VK_PIPELINE_STAGE_BOTTOM_OF_PIPE_BIT;
    ib.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT;
    ib.oldLayout = VK_IMAGE_LAYOUT_GENERAL;
    ib.newLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
    ib.image = g_eng.swapchainImages()[imgIdx];
    ib.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    VkDependencyInfo di{};
    di.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO;
    di.imageMemoryBarrierCount = 1;
    di.pImageMemoryBarriers = &ib;
    vkCmdPipelineBarrier2(cb, &di);
    
    fprintf(stderr, "[frame] submitFrame\n"); fflush(stderr);
    g_eng.submitFrame(cb);
    
    // Update trail index for next frame
    trailIdx = dstTrail;

    fprintf(stderr, "[frame] present\n"); fflush(stderr);
    g_eng.present(imgIdx);
  }

  audio::shutdown();
  g_particles.destroy();
  g_renderer.destroy();
  g_imgui.shutdown();
  g_eng.shutdown();
  return 0;
}
