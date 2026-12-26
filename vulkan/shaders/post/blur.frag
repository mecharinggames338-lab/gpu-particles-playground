#version 450
layout(location = 0) in vec2 vUV;
layout(set = 0, binding = 0) uniform sampler2D uTex;
layout(push_constant) uniform Push { vec2 dir; } pc;
layout(location = 0) out vec4 fragColor;
void main(){
  vec3 c = texture(uTex, vUV).rgb * 0.227027;
  vec2 o1 = pc.dir * 1.3846153846;
  vec2 o2 = pc.dir * 3.2307692308;
  c += (texture(uTex, vUV + o1).rgb + texture(uTex, vUV - o1).rgb) * 0.3162162162;
  c += (texture(uTex, vUV + o2).rgb + texture(uTex, vUV - o2).rgb) * 0.0702702703;
  fragColor = vec4(c, 1.0);
}