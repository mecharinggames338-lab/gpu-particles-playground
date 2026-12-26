#version 450
// fullscreen triangle from gl_VertexIndex (no vertex buffer)
layout(location = 0) out vec2 vUV;
void main(){
  vec2 pos = vec2((gl_VertexIndex == 1) ? 3.0 : -1.0, (gl_VertexIndex == 2) ? 3.0 : -1.0);
  vUV = pos * 0.5 + 0.5;
  gl_Position = vec4(pos, 0.0, 1.0);
}