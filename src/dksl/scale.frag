#version 460
// a whole picture onto one of another size, alpha included (Auto resolution changes size while playing)
layout(binding = 0) uniform sampler2D t;
layout(std140, binding = 0) uniform U { vec4 px; };
layout(location = 0) out vec4 o;
void main() { o = textureLod(t, gl_FragCoord.xy * px.xy, 0.0); }
