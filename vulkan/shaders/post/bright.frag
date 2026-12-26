#version 450
layout(location = 0) in vec2 vUV;
layout(set = 0, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform Push { float threshold; } pc;
layout(location = 0) out vec4 fragColor;
void main(){
  vec3 c = texture(uTex, vUV).rgb;
  float l = max(max(c.r, c.g), c.b);
  float w = max(l - pc.threshold, 0.0) / max(l, 1e-4);
  fragColor = vec4(c * w, 1.0);
}