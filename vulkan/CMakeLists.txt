cmake_minimum_required(VERSION 3.22)
project(vulkan_particles CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  set(CMAKE_BUILD_TYPE Release)
endif()

include(FetchContent)
set(FETCHCONTENT_QUIET OFF)

# --- Vulkan headers (header-only) ---
FetchContent_Declare(vulkanheaders
  GIT_REPOSITORY https://github.com/KhronosGroup/Vulkan-Headers.git
  GIT_TAG v1.3.290)
FetchContent_Populate(vulkanheaders)
set(VULKAN_INCLUDE_DIR ${vulkanheaders_SOURCE_DIR}/include)

# --- Vulkan loader (direct linking via system vulkan-1.lib) ---
# Use the Vulkan loader lib found in RivaTuner SDK
set(VULKAN_LIB "C:/Program Files (x86)/RivaTuner Statistics Server/SDK/Tools/DesktopOverlayHost/vk/Lib/vulkan-1.lib")
if(NOT EXISTS ${VULKAN_LIB})
  message(FATAL_ERROR "vulkan-1.lib not found at ${VULKAN_LIB}")
endif()

# --- VulkanMemoryAllocator (header-only) ---
FetchContent_Declare(vma
  GIT_REPOSITORY https://github.com/GPUOpen-LibrariesAndSDKs/VulkanMemoryAllocator.git
  GIT_TAG v3.3.0)
FetchContent_Populate(vma)
set(VMA_INCLUDE_DIR ${vma_SOURCE_DIR}/include)

# --- GLFW ---
FetchContent_Declare(glfw
  GIT_REPOSITORY https://github.com/glfw/glfw.git
  GIT_TAG 3.4)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
FetchContent_MakeAvailable(glfw)

# --- GLM ---
FetchContent_Declare(glm
  GIT_REPOSITORY https://github.com/g-truc/glm.git
  GIT_TAG 1.0.1)
FetchContent_MakeAvailable(glm)

# --- Dear ImGui (docking) ---
FetchContent_Declare(imgui
  GIT_REPOSITORY https://github.com/ocornut/imgui.git
  GIT_TAG docking)
FetchContent_Populate(imgui)

# --- miniaudio (single-header audio) ---
FetchContent_Declare(miniaudio
  GIT_REPOSITORY https://github.com/mackron/miniaudio.git
  GIT_TAG 0.11.26)
FetchContent_Populate(miniaudio)

# --- glslc: prefer a system Vulkan shader tool; fall back to building shaderc ---
find_program(GLSLC_EXECUTABLE
  NAMES glslc
  HINTS
    "$ENV{VULKAN_SDK}/Bin"
    "$ENV{VULKAN_SDK}/Bin32"
    "C:/Program Files (x86)/Android/AndroidNDK/android-ndk-r23c/shader-tools/windows-x86_64"
    "C:/Program Files (x86)/Android/android-ndk/shader-tools/windows-x86_64"
  DOC "glslc GLSL -> SPIR-V compiler")

if(GLSLC_EXECUTABLE)
  message(STATUS "Using system glslc: ${GLSLC_EXECUTABLE}")
  set(GLSLC_CMD ${GLSLC_EXECUTABLE})
else()
  message(STATUS "System glslc not found - building shaderc from source (slow)...")
  FetchContent_Declare(shaderc
    GIT_REPOSITORY https://github.com/google/shaderc.git
    GIT_TAG main
    GIT_SUBMODULES_RECURSIVE TRUE)
  set(SHADERC_SKIP_TESTS ON CACHE BOOL "" FORCE)
  set(SHADERC_SKIP_EXAMPLES ON CACHE BOOL "" FORCE)
  set(SHADERC_SKIP_COPYRIGHT_CHECK ON CACHE BOOL "" FORCE)
  set(SHADERC_SKIP_EXECUTABLES OFF CACHE BOOL "" FORCE)
  set(SHADERC_ENABLE_WERROR_COMPILE OFF CACHE BOOL "" FORCE)
  FetchContent_MakeAvailable(shaderc)
  set(GLSLC_CMD $<TARGET_FILE:glslc>)
endif()

# --- compile shaders with glslc ---
set(SPV_OUTPUT_DIR ${CMAKE_CURRENT_BINARY_DIR}/shaders)
set(SPV_FILES "")
function(compile_shader src rel)
  get_filename_component(outdir ${SPV_OUTPUT_DIR}/${rel} DIRECTORY)
  set(out ${SPV_OUTPUT_DIR}/${rel})
  # Don't replace extension - rel already includes .spv
  add_custom_command(
    OUTPUT ${out}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${outdir}
    COMMAND ${GLSLC_CMD} --target-env=vulkan1.2 -O -o ${out} ${src}
    DEPENDS ${src}
    COMMENT "glslc ${rel}")
  list(APPEND SPV_FILES ${out})
  set(SPV_FILES ${SPV_FILES} PARENT_SCOPE)
endfunction()

set(SHADER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/shaders)
compile_shader(${SHADER_DIR}/particles/particle.comp  particles/particle.comp.spv)
compile_shader(${SHADER_DIR}/particles/particle.vert   particles/particle.vert.spv)
compile_shader(${SHADER_DIR}/particles/particle.frag   particles/particle.frag.spv)
compile_shader(${SHADER_DIR}/particles/bh.vert         particles/bh.vert.spv)
compile_shader(${SHADER_DIR}/particles/bh.frag         particles/bh.frag.spv)
compile_shader(${SHADER_DIR}/post/fullscreen.vert      post/fullscreen.vert.spv)
compile_shader(${SHADER_DIR}/post/decay.frag           post/decay.frag.spv)
compile_shader(${SHADER_DIR}/post/bright.frag          post/bright.frag.spv)
compile_shader(${SHADER_DIR}/post/blur.frag            post/blur.frag.spv)
compile_shader(${SHADER_DIR}/post/composite.frag       post/composite.frag.spv)

add_custom_target(shaders_spv DEPENDS ${SPV_FILES})

add_executable(vulkan_particles
  src/main.cpp
  src/engine/Engine.cpp
  src/engine/VmaImpl.cpp
  src/engine/Renderer.cpp
  src/engine/ImGuiLayer.cpp
  src/particles/GpuParticleSystem.cpp
  src/audio/Audio.cpp
  ${imgui_SOURCE_DIR}/imgui.cpp
  ${imgui_SOURCE_DIR}/imgui_draw.cpp
  ${imgui_SOURCE_DIR}/imgui_tables.cpp
  ${imgui_SOURCE_DIR}/imgui_widgets.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
  ${imgui_SOURCE_DIR}/backends/imgui_impl_vulkan.cpp)

target_include_directories(vulkan_particles PRIVATE
  ${VULKAN_INCLUDE_DIR}
  ${VMA_INCLUDE_DIR}
  ${imgui_SOURCE_DIR}
  ${imgui_SOURCE_DIR}/backends
  ${miniaudio_SOURCE_DIR}
  src)

target_link_libraries(vulkan_particles PRIVATE
  glfw glm::glm ${VULKAN_LIB})

add_dependencies(vulkan_particles shaders_spv)
if(NOT GLSLC_EXECUTABLE)
  # shaderc was built from source; make sure the glslc tool exists before the
  # shader custom commands run.
  add_dependencies(shaders_spv glslc)
endif()

if(MSVC)
  target_compile_options(vulkan_particles PRIVATE /O2 /W3 /EHsc /utf-8 /DNOMINMAX)
else()
  target_compile_options(vulkan_particles PRIVATE -O3)
endif()

add_custom_command(TARGET vulkan_particles POST_BUILD
  COMMAND ${CMAKE_COMMAND} -E copy_directory ${SPV_OUTPUT_DIR}
          $<TARGET_FILE_DIR:vulkan_particles>/shaders)