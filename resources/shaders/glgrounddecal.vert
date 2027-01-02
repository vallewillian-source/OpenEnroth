layout (location = 0) in vec3 vaPos;
layout (location = 1) in vec3 vaNormal;
layout (location = 2) in vec2 vaTexUV;
layout (location = 3) in float vaLayer;
layout (location = 4) in float vaOpacity;

out vec3 vsPos;
out vec3 vsNorm;
out vec2 texuv;
out float vsLayer;
out float vsOpacity;
out vec4 viewspace;

uniform mat4 view;
uniform mat4 projection;

void main() {
    viewspace = view * vec4(vaPos, 1.0);
    gl_Position = projection * viewspace;
    vsPos = vaPos;
    vsNorm = vaNormal;
    texuv = vaTexUV;
    vsLayer = vaLayer;
    vsOpacity = vaOpacity;
}
