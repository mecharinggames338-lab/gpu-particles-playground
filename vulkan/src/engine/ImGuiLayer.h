#pragma once
#include <vulkan/vulkan.h>
#include <GLFW/glfw3.h>
#include <vector>
#include <string>
#include "particles/GpuParticleSystem.h"

class Engine;

// ImGui integration: docking context, GLFW + Vulkan backends, and the control
// panel for the GPU particle system (presets, black holes, audio reactivity).
class ImGuiLayer {
public:
  bool init(Engine& eng);
  void shutdown();
  void newFrame();
  void render(VkCommandBuffer cmd);

  // shared simulation / black-hole state owned by the app
  ParticleParams params;
  std::vector<BlackHole> blackHoles;
  int selectedBH = -1;
  int hoveredBH = -1;
  bool showPanel = true;
  bool audioEnabled = false;
  float audioGain = 1.0f;
  std::string audioTrack;

  void applyPreset(int preset);
  void resetBlackHoles();
  void drawPanel();

private:
  void drawBlackHoleEditor();

  Engine* m_eng = nullptr;
  VkDescriptorPool m_pool = VK_NULL_HANDLE;
};