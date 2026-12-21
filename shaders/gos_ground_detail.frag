// Ground detail (GROUND-DETAIL.md, layer b): drawn over the colour map with
// gos_Alpha_Modulate2X in place of the stock detail texture, so 0.5 leaves
// the ground as it is. Three scales:
//   macro variation over tens to hundreds of metres (the noise texture)
//   mid detail: the map's own detail texture, hex tiled, so it never repeats
//   high only: relief near the camera, lit by the sun, so a low sun shows it

#include <include/noise.hglsl>

#define PREC highp

in PREC vec2 Texcoord;
in PREC float FogValue;

layout (location=0) out PREC vec4 FragColor;

uniform sampler2D tex1;            // the map's detail texture
uniform sampler2D tex2;            // ground_noise.h: r large, g medium, b hue, a relief
uniform PREC vec4 fog_color;
// x: world units across the map, y: metres per world unit, z: 1 low, 2 high
uniform PREC vec4 gd_params;
// xyz: towards the sun in the map frame (x east, y south, z up)
uniform PREC vec4 gd_sun;

const PREC float SQRT3 = 1.7320508;
const PREC float MID_REPEATS_PER_METRE = 1.0 / 6.0;
// half the strength the mockups showed: the user's choice (GROUND-DETAIL.md)
const PREC float MID_STRENGTH = 0.5;

// Hex tiling (Mikkelsen 2022, as the remaster's terrain_hex_tiling): three
// copies of the texture on a triangle grid, each shifted and turned at
// random, blended by the barycentric weights sharpened. No grid repeats.
PREC vec3 hexTiled(PREC vec2 uv)
{
    PREC vec2 s = vec2(uv.x - uv.y / SQRT3, uv.y * 2.0 / SQRT3) * 1.5;
    PREC vec2 b = floor(s);
    PREC vec2 f = s - b;
    PREC float t = 1.0 - f.x - f.y;
    ivec2 v0, v1, v2;
    PREC vec3 w;
    if (t > 0.0) {
        v0 = ivec2(b); v1 = ivec2(b) + ivec2(0, 1); v2 = ivec2(b) + ivec2(1, 0);
        w = vec3(t, f.y, f.x);
    } else {
        v0 = ivec2(b) + ivec2(1, 1); v1 = ivec2(b) + ivec2(1, 0); v2 = ivec2(b) + ivec2(0, 1);
        w = vec3(-t, 1.0 - f.y, 1.0 - f.x);
    }
    w = w * w * w;
    w /= (w.x + w.y + w.z);

    PREC vec2 dx = dFdx(uv);
    PREC vec2 dy = dFdy(uv);
    PREC vec3 sum = vec3(0.0);
    ivec2 vs[3] = ivec2[3](v0, v1, v2);
    for (int i = 0; i < 3; ++i)
    {
        PREC vec2 r = gd_hash22(vs[i]);
        // a turn from the hash without sin and cos: a direction, normalised
        PREC vec2 cs = normalize(r * 2.0 - 1.0 + vec2(1e-3, 0.0));
        PREC mat2 rot = mat2(cs.x, cs.y, -cs.y, cs.x);
        PREC vec2 q = rot * uv + r * 17.0;
        sum += w[i] * textureGrad(tex1, q, rot * dx, rot * dy).rgb;
    }
    return sum;
}

// clods and stones at about 1.5 m and 0.4 m: the relief channel spans 24 m
PREC float height(PREC vec2 m)
{
    return 0.65 * texture(tex2, m / 24.0).a + 0.35 * texture(tex2, m / 6.4 + vec2(0.37, 0.61)).a;
}

void main(void)
{
    PREC vec2 m = Texcoord * gd_params.x * gd_params.y;   // metres on the map
    PREC vec3 k = vec3(1.0);   // multiplier on the colour map

    // macro: the large channel spans 2 km (features of about 250 m), the
    // medium one 560 m (about 35 m)
    PREC float big = texture(tex2, m / 2048.0).r;
    PREC float mid = texture(tex2, m / 560.0 + vec2(0.31, 0.11)).g;
    PREC float hue = texture(tex2, m / 1500.0 + vec2(0.05, 0.91)).b;
    PREC float l = 1.0 + 0.30 * (big - 0.5) + 0.18 * (mid - 0.5);
    k *= l * vec3(1.0 + 0.10 * (hue - 0.5), 1.0, 1.0 - 0.12 * (hue - 0.5));

    // mid detail: the detail texture hex tiled, around 1; high adds a second,
    // larger copy (each copy is three reads with explicit gradients)
    PREC vec2 uv = m * MID_REPEATS_PER_METRE;
    PREC vec3 mean = max(textureLod(tex1, vec2(0.5), 20.0).rgb, vec3(0.05));
    PREC vec3 d = hexTiled(uv) / mean;
    if (gd_params.z > 1.5)
        d = 0.5 * (d + hexTiled(uv * 0.23 + vec2(0.37, 0.71)) / mean);
    k *= mix(vec3(1.0), d, MID_STRENGTH);

    if (gd_params.z > 1.5)
    {
        // metres a pixel covers: relief fades in under about 0.25 m a pixel,
        // times the reach (gd_params.w: 1, 2.5 or 5; GroundDetailReach)
        PREC float px = max(length(dFdx(m)), length(dFdy(m)));
        PREC float near = 1.0 - smoothstep(0.08 * gd_params.w, 0.35 * gd_params.w, px);
        if (near > 0.0)
        {
            PREC float e = 0.12;
            PREC float h0 = height(m);
            PREC float hx = height(m + vec2(e, 0.0));
            PREC float hy = height(m + vec2(0.0, e));
            PREC vec3 n = normalize(vec3(-(hx - h0) / e * 0.55, -(hy - h0) / e * 0.55, 1.0));
            PREC vec3 L = normalize(gd_sun.xyz);
            PREC float shade = max(dot(n, L), 0.0) / max(L.z, 0.25);
            k *= mix(1.0, clamp(shade, 0.35, 1.7), near);
        }
    }

    PREC vec3 o = 0.5 * k;
    if (fog_color.x > 0.0 || fog_color.y > 0.0 || fog_color.z > 0.0 || fog_color.w > 0.0)
        o = mix(vec3(0.5), o, FogValue);
    FragColor = vec4(clamp(o, 0.0, 1.0), 1.0);
}
