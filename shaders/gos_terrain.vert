//#version 300 es

// The terrain's colour map, cement and overlays (and later the water) with the
// ground term (planning/future-features/GRAPHICS-TERRAIN.md): as gos_tex_vertex,
// plus the world position of each vertex, rebuilt from its projected screen
// position, so the fragment shader can look the map up.

layout(location = 0) in vec4 pos;
layout(location = 1) in vec4 color;
layout(location = 2) in vec4 fog;
layout(location = 3) in vec2 texcoord;

uniform mat4 mvp;
// (x, y, z, 1) / rhw, the vertex as the camera projected it, back to the world
// (Camera::projectZWith undone; mclib/txmmgr.cpp sets it per frame and eye)
uniform mat4 ground_unproject;

out vec4 Color;
out float FogValue;
out vec2 Texcoord;
out vec3 World;

void main(void)
{
    vec4 p = mvp * vec4(pos.xyz, 1);
    gl_Position = p / pos.w;
    Color = color;
    FogValue = fog.w;
    Texcoord = texcoord;
    // w may carry a sign (a VR eye's or the cinematic camera's terrain): the
    // division by the rebuilt w takes it out
    vec4 w = ground_unproject * (vec4(pos.xyz, 1.0) / pos.w);
    World = w.xyz / w.w;
}
