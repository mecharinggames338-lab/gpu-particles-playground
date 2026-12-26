#include "engine/ImGuiLayer.h"
#include "engine/Engine.h"
#include "audio/Audio.h"
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_vulkan.h"
#include <cstdio>
#include <cmath>
#include <random>

static void checkVk(VkResult r){ if (r != VK_SUCCESS) fprintf(stderr, "[imgui] vk result %d\n", (int)r); }

bool ImGuiLayer::init(Engine& eng){
  m_eng = &eng;
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  ImGuiIO& io = ImGui::GetIO(); (void)io;
  io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
  io.IniFilename = nullptr;
  ImGui::StyleColorsDark();

  ImGui_ImplGlfw_InitForVulkan(eng.window(), true);

  ImGui_ImplVulkan_InitInfo ii{};
  ii.ApiVersion = VK_API_VERSION_1_3;
  ii.Instance = eng.instance();
  ii.PhysicalDevice = eng.physical();
  ii.Device = eng.device();
  ii.QueueFamily = eng.queueFamily();
  ii.Queue = eng.queue();
  ii.DescriptorPoolSize = 32;
  ii.MinImageCount = eng.frameCount();
  ii.ImageCount = eng.frameCount();
  ii.UseDynamicRendering = true;
  ii.PipelineInfoMain.PipelineRenderingCreateInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO;
  ii.PipelineInfoMain.PipelineRenderingCreateInfo.colorAttachmentCount = 1;
  VkFormat fmt = eng.format();
  ii.PipelineInfoMain.PipelineRenderingCreateInfo.pColorAttachmentFormats = &fmt;
  ii.CheckVkResultFn = checkVk;
  if (!ImGui_ImplVulkan_Init(&ii)) return false;

  // default black holes: a small orbiting pair
  resetBlackHoles();
  return true;
}

void ImGuiLayer::shutdown(){
  ImGui_ImplVulkan_Shutdown();
  ImGui_ImplGlfw_Shutdown();
  ImGui::DestroyContext();
}

void ImGuiLayer::newFrame(){
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();
}

void ImGuiLayer::render(VkCommandBuffer cmd){
  ImGui::Render();
  ImGui_ImplVulkan_RenderDrawData(ImGui::GetDrawData(), cmd);
}

void ImGuiLayer::resetBlackHoles(){
  blackHoles.clear();
  BlackHole a; a.posAndMass = glm::vec4(-40, 0, 0, 60); a.colorAndFlags = glm::vec4(1.0f, 0.6f, 0.2f, 1); a.spin = 1.0f;
  BlackHole b; b.posAndMass = glm::vec4(40, 0, 0, 60); b.colorAndFlags = glm::vec4(0.3f, 0.6f, 1.0f, 1); b.spin = -1.0f;
  blackHoles.push_back(a);
  blackHoles.push_back(b);
  selectedBH = 0;
}

void ImGuiLayer::applyPreset(int preset){
  std::mt19937 rng(12345);
  std::uniform_real_distribution<float> u(-1, 1);
  // presets are applied by main via a callback; here we just set flags
  params.palette = preset % 4;
}
void ImGuiLayer::drawBlackHoleEditor(){
  if (!ImGui::BeginPopup("bh_editor")) return;
  if (selectedBH >= 0 && selectedBH < (int)blackHoles.size()){
    BlackHole& bh = blackHoles[selectedBH];
    ImGui::Text("Black Hole #%d", selectedBH);
    ImGui::SliderFloat("mass", &bh.posAndMass.w, 10.0f, 200.0f);
    ImGui::SliderFloat3("position", &bh.posAndMass.x, -200.0f, 200.0f);
    ImGui::ColorEdit3("color", &bh.colorAndFlags.x);
    ImGui::SliderFloat("spin", &bh.spin, -3.0f, 3.0f);
    const char* modes[] = { "Off", "Attract", "Repel" };
    int flag = bh.colorAndFlags.w > 0 ? 1 : (bh.colorAndFlags.w < 0 ? 2 : 0);
    if (ImGui::Combo("mode", &flag, modes, IM_ARRAYSIZE(modes))){
      bh.colorAndFlags.w = (flag == 1) ? 1.0f : (flag == 2 ? -1.0f : 0.0f);
    }
    if (ImGui::Button("Remove")){
      blackHoles.erase(blackHoles.begin() + selectedBH);
      selectedBH = -1;
      ImGui::CloseCurrentPopup();
    }
  }
  ImGui::EndPopup();
}

void ImGuiLayer::drawPanel(){
  if (!showPanel) return;
  ImGui::Begin("Particles & Black Holes", &showPanel);

  if (ImGui::CollapsingHeader("Simulation", ImGuiTreeNodeFlags_DefaultOpen)){
    ImGui::SliderFloat("dt", &params.dt, 0.001f, 0.05f);
    ImGui::SliderFloat("gravity", &params.gravity, 0.0f, 5000.0f);
    ImGui::SliderFloat("turbulence", &params.turbulence, 0.0f, 5.0f);
    ImGui::SliderFloat("damping", &params.damping, 0.0f, 0.1f);
    ImGui::SliderFloat("max speed", &params.maxSpeed, 10.0f, 500.0f);
    ImGui::SliderFloat("bound", &params.bound, 100.0f, 1000.0f);
    ImGui::Separator();
    ImGui::SliderFloat("point size", &params.pointSize, 0.5f, 5.0f);
    ImGui::SliderFloat("brightness", &params.brightness, 0.01f, 1.0f);
    const char* palettes[] = { "Fire", "Ice", "Toxic", "Mono" };
    ImGui::Combo("palette", &params.palette, palettes, IM_ARRAYSIZE(palettes));
  }

  if (ImGui::CollapsingHeader("Mouse", ImGuiTreeNodeFlags_DefaultOpen)){
    const char* modes[] = { "None", "Attract", "Repel" };
    ImGui::Combo("mode", &params.mouseMode, modes, IM_ARRAYSIZE(modes));
    ImGui::SliderFloat("force", &params.mouseForce, 0.0f, 2000.0f);
    ImGui::SliderFloat("radius", &params.mouseRadius, 10.0f, 200.0f);
  }

  if (ImGui::CollapsingHeader("Black Holes", ImGuiTreeNodeFlags_DefaultOpen)){
    if (ImGui::Button("Reset")) resetBlackHoles();
    ImGui::SameLine();
    if (ImGui::Button("Add") && blackHoles.size() < 16){
      BlackHole bh;
      bh.posAndMass = glm::vec4(0, 0, 0, 60);
      bh.colorAndFlags = glm::vec4(1, 0.5f, 0.2f, 1);
      bh.spin = 1.0f;
      blackHoles.push_back(bh);
      selectedBH = (int)blackHoles.size() - 1;
    }
    params.bhCount = (int)blackHoles.size();
    for (int i = 0; i < (int)blackHoles.size(); i++){
      char label[32]; snprintf(label, sizeof(label), "BH #%d", i);
      if (ImGui::Selectable(label, selectedBH == i)){
        selectedBH = i;
        ImGui::OpenPopup("bh_editor");
      }
    }
    drawBlackHoleEditor();
  }

  if (ImGui::CollapsingHeader("Audio", ImGuiTreeNodeFlags_DefaultOpen)){
    ImGui::Checkbox("enable audio reactivity", &audioEnabled);
    ImGui::SliderFloat("gain", &audioGain, 0.1f, 5.0f);
    if (audioEnabled){
      float b = params.bass, m = params.mid, h = params.high;
      ImGui::SliderFloat("bass", &b, 0, 1); ImGui::SliderFloat("mid", &m, 0, 1); ImGui::SliderFloat("high", &h, 0, 1);
      params.bass = b; params.mid = m; params.high = h;
    }
  }

  ImGui::End();
}