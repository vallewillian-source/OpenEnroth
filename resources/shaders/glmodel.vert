layout (location = 0) in vec3 vaPos;
layout (location = 1) in vec3 vaNormal;
layout (location = 2) in vec2 vaTexUV;

out vec3 vsPos;
out vec3 vsNorm;
out vec2 texuv;
out vec4 viewspace;

uniform mat4 view;
uniform mat4 projection;
uniform mat4 model;

void main() {
    vec4 worldPos = model * vec4(vaPos, 1.0);
    viewspace = view * worldPos;
    gl_Position = projection * viewspace;

    vsPos = worldPos.xyz;
    vsNorm = normalize(mat3(model) * vaNormal);
    texuv = vaTexUV;
}
