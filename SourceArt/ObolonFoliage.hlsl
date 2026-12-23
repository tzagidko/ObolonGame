// Obolon | leaf and grass cards. The drawing brings its own outlines, the tint its species and season.
float4 t = Texture2DSample(Atlas, AtlasSampler, UV);
float3 tint = pow(max(VC.rgb, 0.0), 2.2);
float r = frac(Rnd * 5.13 + .3), q = frac(Rnd * 11.9 + .7);
float3 dry = tint * float3(1.13, .99, .66);
tint = lerp(tint, dry, saturate(Dryness * (.35 + q)));
tint *= 1.0 + (r - .5) * .34 * ColorVariation;
float3 c = t.rgb * tint * float3(1.55, 1.72, 1.62);
c *= lerp(1.0, .72, saturate(Wetness));
return float4(c, t.a);
