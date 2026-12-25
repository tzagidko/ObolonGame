// Obolon | weapons and gear. One texture with four masks (scratches, blots, hatching, grain), everything else is drawn from the corners.
// L.x = surface, L.y = edge 0..1, VC.rgb = colour (sRGB), VC.a = baked shading. Worn 0..1 and Seed belong to the item, not to the model.
// Returns colour and roughness.
int id = Surface >= 0 ? (int)round(Surface) : (int)clamp(floor(L.x * 16.0), 0.0, 15.0);
float edge = saturate(L.y), W = saturate(max(Worn, WornBase));
float2 p = UV + float2(Seed * .371, Seed * .713);
float4 m = Texture2DSample(Marks, MarksSampler, p);
float4 k = Texture2DSample(Marks, MarksSampler, p * 2.6 + .31);
float4 big = Texture2DSample(Marks, MarksSampler, p * .45 + .17);
float3 tint = pow(max(VC.rgb, 0.0), 2.2);
tint *= 1.0 + (Seed - .5) * .14 * ColorVariation;
bool metal = id == 6 || id == 7 || id == 8, wood = id == 9, poly = id == 13, cloth = id == 11 || id == 12, glass = id == 14, glow = id == 15, paint = id == 0;
if (glass) { float s = smoothstep(.45, .5, frac(p.x * 3.1 + p.y * 2.3)) * .35; return float4(lerp(tint * .55, float3(.75, .85, .88), s), .12); }
if (glow) return float4(tint, .6);
float3 c = tint;
if (metal) c *= .9 + .2 * m.g;
else if (wood) c *= lerp(1.16, .62, m.a);
else if (poly) c *= .94 + .12 * k.g;
else if (cloth) { float2 q = frac(UV * 46.0) - .5; c *= .9 + .16 * step(0.0, q.x * q.y) + .08 * (m.g - .5); }
else c *= .95 + .1 * m.g;
// Checkered grip: two families of slanted cuts, .26 cm apart. Far away they melt into an even shade.
if (id == 10)
{
    float2 g = abs(frac(float2(UV.x + UV.y, UV.x - UV.y) * 25.0) - .5);
    float cut = smoothstep(.33, .45, max(g.x, g.y)), far = saturate(max(fwidth(UV.x), fwidth(UV.y)) * 50.0 - .25);
    c *= lerp(1.12 - .6 * cut, .88, far);
}
// Pen hatching lies in the shaded corners, as on the walls of the city.
float dark = 1.0 - saturate((VC.a - .42) / .58);
c *= 1.0 - .3 * m.b * smoothstep(.18, .55, dark) - .09 * k.b * (wood || cloth ? 0.0 : 1.0);
// A coat of paint chosen by the player; it wears off like any other.
float coat = (metal || paint || poly || wood) ? Paint.a : 0.0;
c = lerp(c, Paint.rgb * (.86 + .24 * m.g), coat);
bool painted = paint || coat > .1;
// Edges first, then scratches, then whole chips.
float bareEdge = saturate((edge * (.22 + W * 1.25) * EdgeWear + (m.g - .5) * .9 - .42) * 7.0);
float scratch = saturate(max(k.r * smoothstep(.12, .75, W + .08), big.r * smoothstep(.4, .85, W)) * 1.3) * ScratchAmount;
float chip = painted ? smoothstep(1.0 - .5 * W * PaintDamage, 1.03 - .5 * W * PaintDamage, m.g * .8 + k.g * .2) : 0.0;
float3 under = wood ? tint * 1.7 + .06 : cloth ? tint * 1.35 + .04 : poly ? tint * 1.6 + .05 : float3(.40, .42, .44) * (.85 + .3 * k.g);
float bare = saturate(max(max(bareEdge * (cloth ? .5 : 1.0), scratch * (cloth ? .25 : poly ? .6 : .85)), chip) * MetalWear);
c = lerp(c, under, bare);
c *= 1.0 - .55 * chip * (1.0 - smoothstep(1.03 - .5 * W * PaintDamage, 1.08 - .5 * W * PaintDamage, m.g * .8 + k.g * .2)); // ink round a chip
float rust = (metal || paint) ? smoothstep(1.02 - .62 * saturate(W - .22) * RustAmount, 1.12 - .62 * saturate(W - .22) * RustAmount, big.g * .55 + k.g * .45 + edge * .08) : 0.0;
c = lerp(c, float3(.30, .095, .035) * (.6 + .8 * k.g), saturate(rust) * .92);
float dirt = smoothstep(.98 - .75 * W * DirtAmount, 1.25 - .75 * W * DirtAmount, big.g * .8 + dark * .5);
c = lerp(c, float3(.13, .10, .07) * (.8 + .5 * m.g), saturate(dirt) * .7);
// Worn out: rough seams of a home repair.
float seam = smoothstep(.72, .86, W) * smoothstep(.45, .7, big.r);
c = lerp(c, float3(.62, .60, .55) * (.7 + .6 * k.b), seam * (cloth ? .3 : .8));
c *= lerp(float3(.40, .38, .47), float3(1, 1, 1), 1.0 - dark);
float rough = metal ? lerp(.46, .34, bare) : wood ? .62 : cloth ? .95 : poly ? .66 : .58;
rough = lerp(rough, .92, saturate(rust + dirt * .6)) * Roughness;
float wet = saturate(Wetness);
return float4(c * lerp(1.0, .74, wet), saturate(rough * lerp(1.0, .4, wet)));
