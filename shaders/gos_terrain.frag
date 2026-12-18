//#version 300 es

// The terrain with the ground term: the colour map (or cement, or an overlay)
// times the light the bake left at this spot of the map. tex2 holds, per map
// texel (code/groundbake.cpp, mclib/ground_bake.h):
//   r: the light left by buildings' and trees' shadows (1 lit)
//   g: ambient occlusion, already weighed by the ambient's share (1 open)
//   b: the light left by the terrain's own relief shadow (1 lit); the colour
//      map has that burnt in already, so only cement and overlays take it
//   a: signed depth below the water plane, for the shoreline
// The ground term changes no alpha: blended overlays keep their edges.

#define PREC highp

in PREC vec4 Color;
in PREC vec2 Texcoord;
in PREC float FogValue;
in PREC vec3 World;

layout (location=0) out PREC vec4 FragColor;

uniform sampler2D tex1;
uniform sampler2D tex2;
uniform PREC vec4 fog_color;
// x, y: the map's north-west corner in world units; z: 1 / the map's side; w: unused
uniform PREC vec4 ground_map;
// x: how much of the ground term to show (0 off, 1 on); y: the relief shadow's
// weight (0 where the colour map has the relief's shadows burnt in); z: the
// object shadows' weight (0 with the Shadows option off); w: unused
uniform PREC vec4 ground_params;

// Room for the procedural ground detail to come (rocks, ground cover, detail
// normals, macro variation): a colour multiplier from the spot on the map.
PREC vec3 ground_detail(PREC vec3 world, PREC vec2 map_uv)
{
    return vec3(1.0);
}

void main(void)
{
    PREC vec4 c = Color.bgra;
    PREC vec4 tex_color = texture(tex1, Texcoord);
    c *= tex_color;

#ifdef ALPHA_TEST
    if(tex_color.a == 0.0)
        discard;
#endif

    PREC vec2 map_uv = vec2(World.x - ground_map.x, ground_map.y - World.y) * ground_map.z;
    PREC vec4 g = texture(tex2, map_uv);
    PREC float light = mix(1.0, g.r, ground_params.z) * g.g * mix(1.0, g.b, ground_params.y);
    // off the map (the border, the horizon) there is nothing baked
    PREC vec2 inside = step(vec2(0.0), map_uv) * step(map_uv, vec2(1.0));
    c.rgb *= mix(1.0, light, ground_params.x * inside.x * inside.y);
    c.rgb *= ground_detail(World, map_uv);

    if(fog_color.x>0.0 || fog_color.y>0.0 || fog_color.z>0.0 || fog_color.w>0.0)
        c.rgb = mix(fog_color.rgb, c.rgb, FogValue);
    FragColor = c;
}
