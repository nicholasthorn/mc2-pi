// ProceduralBeams (render_options.h): a laser beam's ribbons drawn as a
// profile instead of the sprite texture, so the beam stays sharp at any
// distance and resolution. The two crossed ribbons of a beam
// (code/weaponbolt.cpp) carry: Texcoord.x along the beam, in the sprite's
// repeats, scrolling with the shot; Texcoord.y across it, 0 to 1; Color the
// beam's own colours, edge to middle. Drawn additive (ONE, ONE), as every
// effects list is (MC_TextureManager::renderLists): the alpha is not used.

#define PREC highp

#include <include/grade.hglsl>

in PREC vec4 Color;
in PREC vec2 Texcoord;
in PREC float FogValue;

layout (location=0) out PREC vec4 FragColor;

uniform PREC vec4 fog_color;

PREC float hash11(PREC float n)
{
    return fract(sin(n * 12.9898) * 43758.5453);
}

// value noise along the beam, smooth between whole numbers
PREC float noise1(PREC float x)
{
    PREC float i = floor(x);
    PREC float f = fract(x);
    PREC float u = f * f * (3.0 - 2.0 * f);
    return mix(hash11(i), hash11(i + 1.0), u);
}

void main(void)
{
    PREC vec4 tint = Color.bgra;
    // 0 in the middle, 1 at the ribbon's edge
    PREC float r = abs(2.0 * Texcoord.y - 1.0);
    // the cross-section: a narrow bright core inside a soft body
    PREC float c = max(cos(r * 1.5707963), 0.0);
    PREC float body = c * c * c;
    PREC float core = pow(c, 18.0);
    // lumps of energy along the beam, at two scales; they move with the
    // shot, as Texcoord.x scrolls
    PREC float x = Texcoord.x * 3.0;
    PREC float lumps = 0.65 * noise1(x) + 0.35 * noise1(x * 2.7 + 5.3);
    PREC float hot = smoothstep(0.55, 0.95, lumps) * core;
    PREC vec3 col = tint.rgb * (0.9 + 0.6 * lumps) * body + vec3(1.0) * (core * 0.9 + hot * 0.8);
    PREC float a = clamp(body * (0.55 + 0.45 * lumps) + core, 0.0, 1.0) * tint.a;
    col *= tint.a;
    if(fog_color.x>0.0 || fog_color.y>0.0 || fog_color.z>0.0 || fog_color.w>0.0)
        col *= FogValue;    // premultiplied: the fog takes the glow away
    FragColor = vec4(grade(col), a);
}
