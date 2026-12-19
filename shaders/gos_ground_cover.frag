// Ground cover (GROUND-DETAIL.md, layer a): lit as the meshes are, fogged
// as they are.

#define PREC highp

#include <include/lighting.hglsl>

in PREC vec3 Normal;
in PREC vec3 WorldPos;
in PREC vec4 Color;

layout (location=0) out PREC vec4 FragColor;

void main(void)
{
    // a grass blade is one sheet: its upward side is lit, whichever way it faces
    PREC vec3 n = (Color.a < 0.5 && Normal.y < 0.0) ? -Normal : Normal;
    PREC vec3 c = Color.rgb * calc_light(n, vec3(0.0));
    c = apply_fog(c, WorldPos, g_scene.cameraPos.xyz);
    FragColor = vec4(c, 1.0);
}
