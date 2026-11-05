#version 450

layout(location = 0) in vec3 fragColor;

layout(push_constant) uniform PushConstants {
    mat4 mvp;
    vec4 forceColor;
} pc;

layout(location = 0) out vec4 outColor;

void main() {
    if (pc.forceColor.a > 0.5) {
        outColor = vec4(pc.forceColor.rgb, 1.0);  // принудительный цвет (чёрный)
    } else {
        outColor = vec4(fragColor, 1.0);          // цвет вершины
    }
}