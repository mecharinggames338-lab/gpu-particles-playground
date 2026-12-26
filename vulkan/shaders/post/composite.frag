#version 450
layout(location = 0) in vec2 vUV;
layout(set = 0, binding = 0) uniform sampler2D uScene;
layout(set = 0, binding = 1) uniform sampler2D uBloom;
layout(push_constant) uniform Push {
  float intensity;
  float exposure;
  float audioHigh;
  float audioReact;
} pc;
layout(location = 0) out vec4 fragColor;

vec3 aces(vec3 x){
  const float a = 2.51, b = 0.03, c = 2.43, d = 0.59, e = 0.14;
  return clamp((x * (a * x + b)) / (x * (c * x + d) + e), 0.0, 1.0);
}

void main(){
  vec3 scene = texture(uScene, vUV).rgb;
  vec3 bloom = texture(uBloom, vUV).rgb;
  vec3 col = scene + bloom * pc.intensity;
  col *= pc.exposure;
  // high frequencies add a subtle golden lift
  col = mix(col, col * vec3(1.05, 1.0, 0.9), pc.audioReact * pc.audioHigh * 0.3);
  col = aces(col);
  col = pow(col, vec3(1.0 / 2.2));
  fragColor = vec4(col, 1.0);
}