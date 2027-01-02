layout (location = 0) in vec3 vaPos;
layout (location = 1) in vec2 vaTexUV;
layout (location = 2) in vec3 vaNormal;

out vec3 vsPos;
out vec3 vsNorm;
out vec2 texuv;
out vec4 viewspace;

uniform mat4 view;
uniform mat4 projection;

void main() {
    viewspace = view * vec4(vaPos, 1.0);
    gl_Position = projection * viewspace;

    vsPos = vaPos;
    vsNorm = vaNormal;
    texuv = vaTexUV;
}
