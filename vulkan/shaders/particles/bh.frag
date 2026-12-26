#version 450
// procedural black hole: dark event horizon + glowing accretion disk (HDR, feeds bloom)
layout(location = 0) in vec2 vUV;
layout(location = 1) in vec4 vColor;
layout(location = 2) in vec4 vMisc;   // time, react, bass, highlight
layout(location = 0) out vec4 fragColor;
void main(){
  float r = length(vUV);
  if (r > 1.0) discard;
  const float horizon = 0.30;
  float core = 1.0 - smoothstep(horizon * 0.85, horizon * 1.05, r);
  float q = (r - horizon * 1.12) / 0.055;
  float ring = exp(-q * q);
  float diskMask = smoothstep(horizon * 0.95, horizon * 1.35, r) * (1.0 - smoothstep(0.55, 1.0, r));
  float ang = atan(vUV.y, vUV.x);
  float spin = vColor.w;
  float streaks = 0.72 + 0.28 * sin(ang * 3.0 + vMisc.x * 2.0 * spin + r * 22.0);
  float disk = diskMask * streaks;
  float sgn = (spin >= 0.0) ? 1.0 : -1.0;
  float dop = vUV.x * sgn;
  vec3 col = vColor.xyz;
  col = mix(col, col * vec3(0.65, 0.85, 1.40), max(dop, 0.0) * 0.85);
  col = mix(col, col * vec3(1.40, 0.75, 0.50), max(-dop, 0.0) * 0.85);
  float react = vMisc.y;
  float bass = vMisc.z;
  float bright = (1.0 + 0.7 * max(dop, 0.0)) * (1.0 + react * bass * 1.2);
  vec3 glow = col * (ring * 3.2 + disk * 1.7) * bright;
  float highlight = vMisc.w;
  float oq = (r - 0.97) / 0.025;
  float outline = highlight * exp(-oq * oq);
  glow += vec3(0.55, 0.80, 1.00) * outline * 2.2;
  float alpha = clamp(core + ring + disk + outline, 0.0, 1.0);
  fragColor = vec4(glow, alpha);
}