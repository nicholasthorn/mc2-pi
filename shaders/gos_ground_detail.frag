// Ground detail (prototype, GROUND-DETAIL.md, layer b): drawn over the colour
// map with gos_Alpha_Modulate2X in place of the stock detail texture, so 0.5
// leaves the ground as it is. Three scales, each a bit of gd_params.z:
//   1: macro variation, world-space noise over tens to hundreds of metres
//   2: mid detail, the map's own detail texture with hex tiling (no repeat)
//   4: detail normal near the camera, lit by the sun, so low sun shows relief

#include <include/noise.hglsl>

#define PREC highp

in PREC vec2 Texcoord;
in PREC float FogValue;

layout (location=0) out PREC vec4 FragColor;

uniform sampler2D tex1;            // the map's detail texture
uniform PREC vec4 fog_color;
// x: world units across the map, y: metres per world unit,
// z: layer bits, w: mid-detail repeats per metre
uniform PREC vec4 gd_params;
// xyz: towards the sun (x east, y north, z up), w: strength 0..1
uniform PREC vec4 gd_sun;

const PREC float SQRT3 = 1.7320508;

// Hex tiling (Mikkelsen 2022, as the remaster's terrain_hex_tiling): three
// copies of the texture on a triangle grid, each shifted and turned at
// random, blended by the barycentric weights sharpened. No grid repeats.
PREC vec3 hexTiled(PREC vec2 uv)
{
    // skew uv onto a triangle grid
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
        PREC float a = r.x * 6.2831853;
        PREC mat2 rot = mat2(cos(a), sin(a), -sin(a), cos(a));
        PREC vec2 q = rot * uv + r * 17.0;
        sum += w[i] * textureGrad(tex1, q, rot * dx, rot * dy).rgb;
    }
    return sum;
}

PREC float height(PREC vec2 m)
{
    // clods and stones at about 1.5 m and 0.4 m
    return 0.65 * gd_value_noise(m / 1.5) + 0.35 * gd_value_noise(m / 0.4 + vec2(13.1, 7.7));
}

void main(void)
{
    PREC vec2 m = Texcoord * gd_params.x * gd_params.y;   // metres on the map
    // metres a pixel covers: decides which scales still show
    PREC float px = max(length(dFdx(m)), length(dFdy(m)));
    int bits = int(gd_params.z + 0.5);
    PREC vec3 k = vec3(1.0);   // multiplier on the colour map

    if ((bits & 1) != 0)
    {
        PREC float big = gd_fbm3(m / 260.0);
        PREC float mid = gd_fbm3(m / 70.0 + vec2(31.0, 11.0));
        PREC float hue = gd_value_noise(m / 180.0 + vec2(5.0, 91.0));
        PREC float l = 1.0 + 0.36 * (big - 0.5) + 0.22 * (mid - 0.5);
        k *= l * vec3(1.0 + 0.10 * (hue - 0.5), 1.0, 1.0 - 0.12 * (hue - 0.5));
    }

    if ((bits & 2) != 0)
    {
        PREC vec2 uv = m * gd_params.w;
        PREC vec3 mean = max(textureLod(tex1, vec2(0.5), 20.0).rgb, vec3(0.05));
        PREC vec3 d = hexTiled(uv) / mean;
        // and a second, larger copy, against the medium-range sameness
        PREC vec3 d2 = hexTiled(uv * 0.23 + vec2(0.37, 0.71)) / mean;
        PREC vec3 det = mix(vec3(1.0), 0.5 * (d + d2), 0.9);
        k *= det;
    }

    if ((bits & 4) != 0)
    {
        // fades in under about 0.25 m a pixel
        PREC float near = 1.0 - smoothstep(0.08, 0.35, px);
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

    PREC vec3 d = mix(vec3(0.5), 0.5 * k, gd_sun.w);
    if (fog_color.x > 0.0 || fog_color.y > 0.0 || fog_color.z > 0.0 || fog_color.w > 0.0)
        d = mix(vec3(0.5), d, FogValue);
    FragColor = vec4(clamp(d, 0.0, 1.0), 1.0);
}
