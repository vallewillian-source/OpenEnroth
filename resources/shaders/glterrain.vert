#include "water.glsl"

layout (location = 0) in vec3 vaPos;
layout (location = 1) in vec2 vaTexUV;
layout (location = 2) in float vaTexLayer;
layout (location = 3) in vec3 vaNormal;
layout (location = 4) in float vaAttrib;

out vec4 vertexColour;
out vec2 texuv;
flat out float olayer;
out vec3 vsPos;
out vec3 vsNorm;
flat out int vsAttrib;
out vec4 viewspace;
out float vsShoreDist;

uniform mat4 view;
uniform mat4 projection;
uniform float waterTime;

void main() {
    int attrib = int(vaAttrib);

    // attrib bits 1..5 hold sqrt-spaced buckets of the distance to the coast, in cells.
    float distBucket = float((attrib >> 1) & 0x1F);
    float shoreDist = distBucket / 12.0;
    shoreDist *= shoreDist;

    vec3 pos = vaPos;
    if ((attrib & 0x1) > 0)
        pos.z += waterHeight(pos.xy, waterTime) * waterWaveDamp(shoreDist);

    viewspace = view * vec4(pos, 1.0);
    gl_Position = projection * view * vec4(pos, 1.0);

    // rgb unused
    vertexColour = vec4(0.0, 0.0, 0.0, 1.0);

    texuv = vaTexUV;
    olayer = vaTexLayer;
    vsPos = pos;
    vsNorm = vaNormal;
    vsAttrib = attrib;
    vsShoreDist = shoreDist;
}
