// Terrain material splat (mods): drawn over the colour map with
// gos_Alpha_Modulate2X, so 0.5 leaves it as it is. tex1 holds the map's
// material weights in RGBA (one channel a material, the whole map 0..1);
// tex2 holds the four materials' tiling textures, 2 x 2, each around a
// middle grey. The colour map keeps the colour and the baked light; the
// materials add the close-up texture. Far away the mipmaps average each
// material to its middle, so the pass fades out by itself.

#define PREC highp

in PREC vec4 Color;
in PREC vec2 Texcoord;
in PREC float FogValue;

layout (location=0) out PREC vec4 FragColor;

uniform sampler2D tex1;
uniform sampler2D tex2;
uniform PREC vec4 fog_color;
// x: material repeats across the map, y: strength (0..1),
// z: inset of each quarter of tex2 against bleeding, in its 0..1 units
uniform PREC vec4 splat_params;

// One material at t: its quarter of tex2, at mip level lod (textureLod:
// cheaper than textureGrad on mobile GPUs, and fract() would make
// texture() pick the top level at the seams)
PREC vec3 tile(PREC vec2 corner, PREC vec2 t, PREC float lod)
{
    PREC float inset = splat_params.z;
    PREC float span = 0.5 - 2.0 * inset;
    return textureLod(tex2, corner + vec2(inset) + fract(t) * span, lod).rgb;
}

// Against the repeat: the material again at 0.37 times the scale, turned
// 37 degrees, averaged with it. Two grids that never line up hide each
// other; the average of two unrelated copies has 1/sqrt(2) of the
// contrast, so it is scaled back up around the middle grey.
const PREC float SECOND_SCALE = 0.37;
const PREC mat2 SECOND_TURN = mat2(0.7986, 0.6018, -0.6018, 0.7986);

PREC vec3 material(PREC vec2 corner, PREC vec2 t, PREC float lod)
{
    PREC vec3 a = tile(corner, t, lod);
    PREC vec3 b = tile(corner, SECOND_TURN * t * SECOND_SCALE + vec2(0.31, 0.57), lod + log2(SECOND_SCALE));
    return vec3(0.5) + (0.5 * (a + b) - vec3(0.5)) * 1.4142;
}

void main(void)
{
    PREC vec4 w = texture(tex1, Texcoord);
    PREC float total = w.r + w.g + w.b + w.a;
    PREC vec3 d = vec3(0.5);
    if(total > 0.004)
    {
        w /= total;
        PREC vec2 t = Texcoord * splat_params.x;
        PREC vec2 dx = dFdx(t);
        PREC vec2 dy = dFdy(t);
        PREC float texels = float(textureSize(tex2, 0).x) * (0.5 - 2.0 * splat_params.z);
        PREC float lod = 0.5 * log2(max(max(dot(dx, dx), dot(dy, dy)), 1e-8)) + log2(texels);
        d = vec3(0.0);
        if(w.r > 0.0) d += w.r * material(vec2(0.0, 0.0), t, lod);
        if(w.g > 0.0) d += w.g * material(vec2(0.5, 0.0), t, lod);
        if(w.b > 0.0) d += w.b * material(vec2(0.0, 0.5), t, lod);
        if(w.a > 0.0) d += w.a * material(vec2(0.5, 0.5), t, lod);
        d = mix(vec3(0.5), d, splat_params.y * min(total, 1.0));
    }

    if(fog_color.x>0.0 || fog_color.y>0.0 || fog_color.z>0.0 || fog_color.w>0.0)
        d = mix(vec3(0.5), d, FogValue);
    FragColor = vec4(d, 1.0);
}
