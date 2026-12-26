#version 450
// billboard quad for a black hole, expanded in world space around center.
layout(push_constant) uniform Push {
  vec4 center;   // xyz + size
  vec4 right;    // xyz
  vec4 up;       // xyz
  vec4 color;    // xyz + spin
  vec4 misc;     // time, react, bass, highlight
  mat4 view;
  mat4 proj;
} pc;
layout(location = 0) out vec2 vUV;
layout(location = 1) out vec4 vColor;
layout(location = 2) out vec4 vMisc;
void main(){
  vec2 c;
  int id = gl_VertexIndex;
  if      (id == 0) c = vec2(-1.0, -1.0);
  else if (id == 1) c = vec2( 1.0, -1.0);
  else if (id == 2) c = vec2( 1.0,  1.0);
  else if (id == 3) c = vec2(-1.0, -1.0);
  else if (id == 4) c = vec2( 1.0,  1.0);
  else              c = vec2(-1.0,  1.0);
  vUV = c;
  vColor = pc.color;
  vMisc = pc.misc;
  float size = pc.center.w;
  vec3 wp = pc.center.xyz + pc.right.xyz * (c.x * size) + pc.up.xyz * (c.y * size);
  gl_Position = pc.proj * pc.view * vec4(wp, 1.0);
}