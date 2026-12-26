#version 450
struct Particle { vec4 pos; vec4 vel; };
layout(set = 0, binding = 0, std430) readonly buffer ParticleBuffer { Particle particles[]; };

layout(push_constant) uniform Push {
  mat4 view;
  mat4 proj;
  float pointSize;
  float bass;
  float react;
  float pad;
} pc;

layout(location = 0) out float vSpeed;

void main(){
  Particle p = particles[gl_VertexIndex];
  vec4 world = vec4(p.pos.xyz, 1.0);
  vec4 viewPos = pc.view * world;
  gl_Position = pc.proj * viewPos;

  float dist = max(length(viewPos.xyz), 1.0);
  gl_PointSize = clamp(pc.pointSize * (220.0 / dist) * (1.0 + pc.react * pc.bass * 0.6), 1.0, 64.0);
  vSpeed = length(p.vel.xyz);
}