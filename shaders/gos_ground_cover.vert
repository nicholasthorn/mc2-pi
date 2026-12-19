// Ground cover (GROUND-DETAIL.md, layer a): stones, grass tufts and bushes,
// instanced, placed by mclib/ground_scatter.h. The mesh is a unit shape in
// the game's frame (z up); each instance places, turns, sizes and tints it.
// Shape space, which wvp_ takes, is the game's (-x, z, y).

#include <include/lighting.hglsl>

layout(location = 0) in vec3 pos;
layout(location = 1) in vec3 normal;
layout(location = 4) in vec4 inst_at;      // world x, y, z (world units), size (world units)
layout(location = 5) in vec4 inst_shape;   // yaw (radians), height scale, reach (world units), contact darkening
layout(location = 6) in vec4 inst_color;   // RGBA8

uniform mat4 wvp_;          // shape space to clip, the eye drawing now
uniform mat4 projection_;
uniform vec4 vp;            // viewport
uniform vec4 cover_focus_;  // xyz: the ground point the items fade round (game frame)

out vec3 Normal;
out vec3 WorldPos;
out vec4 Color;    // a: 0 a grass blade, lit from both sides

void main(void)
{
    // shrink into the ground over the last 30 percent of the reach: nothing pops
    float d = length(inst_at.xy - cover_focus_.xy);
    float reach = inst_shape.z;
    float fade = 1.0 - smoothstep(0.7 * reach, reach, d);

    float c = cos(inst_shape.x);
    float s = sin(inst_shape.x);
    vec3 m = vec3(pos.xy, pos.z * inst_shape.y);
    vec3 game = inst_at.xyz + vec3(c * m.x - s * m.y, s * m.x + c * m.y, m.z) * (inst_at.w * fade);
    vec3 n = vec3(c * normal.x - s * normal.y, s * normal.x + c * normal.y, normal.z / max(inst_shape.y, 0.05));

    vec3 shape = vec3(-game.x, game.z, game.y);
    vec4 p = wvp_ * vec4(shape, 1.0);
    float rhw = 1.0 / p.w;
    p.x = (p.x * rhw) * vp.z + vp.x;
    p.y = (p.y * rhw) * vp.w + vp.y;
    p.z = p.z * rhw;
    // as gos_tex_vertex_lighted: the engine's w is negative in front of the camera
    p.w = -rhw;
    gl_Position = (projection_ * vec4(p.xyz, 1.0)) / p.w;

    Normal = normalize(vec3(-n.x, n.z, n.y));
    WorldPos = shape;
    // darker where it meets the ground: pos.z runs from about -0.3 to 1
    float contact = mix(1.0, clamp(0.55 + 0.6 * (pos.z + 0.3), 0.55, 1.0), inst_shape.w);
    Color = vec4(inst_color.rgb * contact, inst_color.a);
}
