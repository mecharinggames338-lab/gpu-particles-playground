#version 450
layout(location = 0) in vec2 vUV;
layout(set = 0, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform Push { float decay; } pc;
layout(location = 0) out vec4 fragColor;
void main(){
  fragColor = texture(uTex, vUV) * pc.decay;
}