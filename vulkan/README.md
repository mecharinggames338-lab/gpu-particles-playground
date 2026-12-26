# Vulkan GPU Particle System with N-Body Black Holes

A high-performance C++20/Vulkan particle simulation supporting 1,000,000+ particles with interactive black-hole gravity centers, audio reactivity, and HDR bloom post-processing.

## Architecture

### Core Modules

**Engine** (`src/engine/Engine.h/.cpp`)
- Vulkan 1.3 initialization (instance, physical device, logical device, queues)
- VMA (VulkanMemoryAllocator) integration for GPU memory management
- Swapchain management with dynamic rendering support
- Command pool and synchronization primitives

**Renderer** (`src/engine/Renderer.h/.cpp`)
- Offscreen HDR pipeline with ping-pong trail buffers (R16G16B16A16A1_SFLOAT)
- Bloom extraction + separable Gaussian blur chain
- ACES tone mapping composite to swapchain
- All passes use dynamic rendering (no VkRenderPass)

**GpuParticleSystem** (`src/particles/GpuParticleSystem.h/.cpp`)
- 1M+ particle compute simulation (position + velocity in SSBO)
- Up to 16 black-hole gravity centers (CPU N-Body, GPU acceleration)
- Additive point rendering with velocity-based coloring
- Billboard accretion disk rendering for black holes
- Synchronization2 barriers between compute and graphics stages

**ImGuiLayer** (`src/engine/ImGuiLayer.h/.cpp`)
- Dear ImGui docking integration with GLFW + Vulkan backends
- Control panel for simulation parameters, black holes, and audio reactivity
- Real-time parameter adjustment and preset management

**Audio** (`src/audio/Audio.h/.cpp`)
- WASAPI loopback capture for system audio analysis
- FFT-based frequency band extraction (bass/mid/high)
- Optional file playback with direct analysis

### Shaders

**Compute** (`shaders/particles/particle.comp`)
- Velocity Verlet integration with gravity from black holes
- Turbulence, damping, and boundary constraints
- Mouse interaction (attract/repel)
- Audio-reactive force modulation

**Graphics** (`shaders/particles/particle.vert/.frag`)
- Point sprite rendering reading directly from particle SSBO
- Velocity-based color palette (Fire/Ice/Toxic/Mono)
- Additive blending for glow effects

**Black Holes** (`shaders/particles/bh.vert/.frag`)
- Billboard quad rendering with accretion disk effect
- Spin-based rotation and color modulation
- Audio-reactive size pulsing

**Post-Processing** (`shaders/post/`)
- `fullscreen.vert`: fullscreen triangle from gl_VertexID
- `decay.frag`: trail buffer decay (persistence)
- `bright.frag`: bright-pass extraction for bloom
- `blur.frag`: separable Gaussian blur
- `composite.frag`: ACES tone mapping + bloom composite

## Building

### Prerequisites
- CMake 3.22+
- C++20 compatible compiler (MSVC 2019+, Clang 10+, GCC 10+)
- Vulkan SDK (for runtime validation layers, optional)
- Internet connection (FetchContent downloads dependencies)

### Build Steps

```bash
cd c:\dev\gogg\vulkan
mkdir build
cd build
cmake .. -DCMAKE_BUILD_TYPE=Release
cmake --build . --config Release
```

The build system automatically:
1. Fetches dependencies (Vulkan-Headers, volk, VMA, GLFW, GLM, ImGui, miniaudio, shaderc)
2. Compiles GLSL shaders to SPIR-V using glslc
3. Builds the executable with all sources
4. Copies shaders to the output directory

### Dependencies (auto-fetched)
- **Vulkan-Headers**: Vulkan API headers
- **volk**: Vulkan function loader (meta-loader, loads vulkan-1.dll at runtime)
- **VulkanMemoryAllocator**: GPU memory management
- **GLFW**: Windowing and input
- **GLM**: Mathematics (vectors, matrices)
- **Dear ImGui**: Immediate-mode GUI (docking branch)
- **miniaudio**: Audio playback and capture
- **shaderc**: GLSL compiler (builds glslc tool)
## Usage

### Running

```bash
cd build/Release
vulkan_particles.exe
```

### Controls

**Camera**
- Right mouse drag: orbit camera

**Mouse Interaction**
- Left mouse button: attract particles (if mode set in panel)
- Middle mouse button: repel particles (if mode set in panel)

**ImGui Panel**
- **Simulation**: dt, gravity, turbulence, damping, max speed, boundary
- **Mouse**: interaction mode (None/Attract/Repel), force, radius
- **Black Holes**: add/remove/edit black holes (up to 16)
  - Mass, position, color, spin, mode (Off/Attract/Repel)
- **Audio**: enable reactivity, gain, manual band adjustment

### Presets

The system supports multiple particle distribution presets:
- **Galaxy**: spiral disk with orbital velocities
- **Sphere**: spherical shell
- **Torus**: toroidal distribution

Presets are applied at initialization; extend `makeParticles()` in `main.cpp` for runtime switching.

## Performance

- **1M particles**: ~60 FPS on mid-range GPU (GTX 1060+)
- **Compute-bound**: particle count scales with GPU compute power
- **Memory**: ~32 MB for 1M particles (32 bytes/particle)
- **Bloom**: half-resolution for performance

## Technical Details

### Synchronization
- Compute → Graphics barrier using `vkCmdPipelineBarrier2` (Synchronization2)
- Frame pacing with semaphores (image available, render finished)
- Single command buffer per frame (one-shot submission)

### Memory Layout
- **Particle SSBO**: GPU_ONLY, 32 bytes/particle (pos: vec4, vel: vec4)
- **Black Hole SSBO**: HOST_VISIBLE, mapped for CPU updates
- **Trail buffers**: GPU_ONLY, ping-pong for decay effect
- **Bloom buffers**: GPU_ONLY, half-resolution

### Dynamic Rendering
All passes use `vkCmdBeginRendering` / `vkCmdEndRendering` (no VkRenderPass):
- Trail decay pass
- Particle rendering pass
- Black hole rendering pass
- Bloom extraction pass
- Blur passes (horizontal + vertical)
- Composite pass
- ImGui overlay pass

### Push Constants
- **Compute**: ray origin/dir, simulation params, audio bands, mouse state
- **Particle vertex**: view/proj matrices, point size, audio reactivity
- **Particle fragment**: brightness, max speed, palette, audio bands
- **Black hole**: center, billboard axes, color, spin, time, selection
- **Post-processing**: decay factor, threshold, blur direction, composite params

## Extension Points

### Adding New Presets
Extend `makeParticles()` in `main.cpp` with new distribution logic.

### Custom Particle Behavior
Modify `shaders/particles/particle.comp` to add:
- Additional force fields
- Particle lifetime/respawn
- Collision detection
- Inter-particle forces (expensive)

### Advanced Rendering
- Screen-space particle sorting for depth
- Motion blur via velocity-based stretching
- Depth-of-field post-processing
- Volumetric lighting

## Troubleshooting

### "volkInitialize failed"
- Ensure Vulkan runtime is installed (Vulkan SDK or GPU drivers)
- Check `vulkaninfo` command works

### "shader not found"
- Verify shaders were compiled: check `build/shaders/` directory
- Rebuild with `cmake --build . --target shaders_spv`

### Low FPS
- Reduce particle count in `main.cpp` (line ~70)
- Disable bloom in `main.cpp` (comment out bloom passes)
- Check GPU utilization with GPU-Z or nvidia-smi

### ImGui not visible
- Ensure ImGui backend initialized correctly
- Check Vulkan validation layers for errors
- Verify swapchain image view is valid

## License

This project integrates multiple open-source libraries:
- Vulkan API (Khronos Group)
- VMA (GPUOpen)
- GLFW (glfw.org)
- GLM (github.com/g-truc/glm)
- Dear ImGui (ocornut/imgui)
- miniaudio (mackron/miniaudio)
- shaderc (google/shaderc)

See individual library licenses for details.

---

**Built with C++20, Vulkan 1.3, and modern GPU computing techniques.**