// Obolon | environment props. One texture array of hand-drawn surfaces, tinted by the vertex colour.
// L.x = layer, L.y = wear 0..1, VC.rgb = paint (sRGB), VC.a = baked shading. Returns colour and roughness.
float layer = clamp(floor(L.x * 16.0), 0.0, 15.0);
float4 t = Texture2DArraySample(Surf, SurfSampler, float3(UV, layer));
float3 tint = pow(max(VC.rgb, 0.0), 2.2);
// Neighbouring copies differ a little in value and warmth.
float r = frac(Rnd * 7.31 + .17), q = frac(Rnd * 13.7 + .51);
tint *= 1.0 + (r - .5) * .22 * ColorVariation;
tint *= lerp(float3(1, 1, 1), lerp(float3(1.05, 1.0, .93), float3(.94, 1.0, 1.05), q), ColorVariation);
float3 c = lerp(t.rgb, t.rgb * tint, t.a);
static const float RoughOf[16] = {.7, .88, .9, .3, .5, .55, .48, .92, .52, .82, .9, .96, .92, .62, .95, .95};
float rough = RoughOf[(int)layer];
// Dirt in the world's own scale, so it does not repeat with the model. Walls take it as runs, floors as blots.
float up = abs(WNrm.z);
float2 wp = up > .6 ? WPos.xy : float2(WPos.x + WPos.y, -WPos.z);
float4 w = Texture2DSample(Weather, WeatherSampler, wp / 420.0 + Rnd);
float wear = saturate(L.y) ;
float grime = smoothstep(.52, .8, up > .6 ? w.r : max(w.r * .8, w.a)) * wear * DirtAmount;
c *= lerp(float3(1, 1, 1), float3(.66, .60, .53), saturate(grime));
bool metal = layer == 6.0 || layer == 8.0;
float rust = metal ? smoothstep(.62, .8, w.b * .6 + w.a * .5) * wear * RustAmount : 0.0;
c = lerp(c, float3(.30, .095, .035) * (.7 + .6 * w.r), saturate(rust) * .85);
float burn = saturate(BurnAmount * (.55 + w.r));
c = lerp(c, float3(.022, .02, .022), burn * .85);
// Contact shadow as a cool wash instead of plain black.
c *= lerp(float3(.40, .38, .47), float3(1, 1, 1), saturate((VC.a - .42) / .58));
float wet = saturate(max(Wetness * (1.0 - Indoor), LocalWet) );
c *= lerp(1.0, .68, wet);
rough = lerp(rough + grime * .1, rough * .28, wet);
return float4(c, saturate(rough));
