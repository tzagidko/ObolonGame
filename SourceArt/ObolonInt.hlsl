// Obolon | rooms. The same drawn look as ObolonEnv.hlsl with 32 surfaces and values of the instance:
// F0.xy = scale of the texture (0 = 1), F0.z and F1.xy = tint (0 0 0 = none), F1.z = layer + 1 (0 = the model's own layer).
// L.x = layer, L.y = wear, VC.rgb = paint (sRGB), VC.a = baked shading. Returns colour and roughness.
float2 Fit = F0.xy; float3 Dye = float3(F0.z, F1.xy); float Pick = F1.z;
float layer = Pick > .5 ? floor(Pick - .5) : clamp(floor(L.x * 32.0), 0.0, 31.0);
float2 fit = lerp(float2(1, 1), Fit, step(.001, Fit));
float4 t = Texture2DArraySample(Surf, SurfSampler, float3(UV * fit, layer));
float3 tint = pow(max(VC.rgb, 0.0), 2.2) * (dot(Dye, 1) > .001 ? pow(max(Dye, 0.0), 2.2) : 1.0);
float r = frac(Rnd * 7.31 + .17);
tint *= 1.0 + (r - .5) * .14 * ColorVariation;
float3 c = lerp(t.rgb, t.rgb * tint, t.a);
static const float RoughOf[32] = {.7, .88, .9, .3, .5, .55, .48, .92, .52, .82, .9, .96, .92, .62, .95, .95, .9, .9, .42, .5, .97, .24, .26, .3, .9, .5, .95, .85, .6, .95, .9, .92};
float rough = RoughOf[(int)layer];
float up = abs(WNrm.z);
float2 wp = up > .6 ? WPos.xy : float2(WPos.x + WPos.y, -WPos.z);
float4 w = Texture2DSample(Weather, WeatherSampler, wp / 420.0);
float wear = saturate(L.y);
float grime = smoothstep(.50, .82, up > .6 ? w.r : max(w.r * .8, w.a)) * wear * DirtAmount;
c *= lerp(float3(1, 1, 1), float3(.62, .56, .50), saturate(grime));
// Dust lies on what looks up.
float dust = saturate(WNrm.z) * DustAmount * (.35 + .65 * w.r) * wear;
c = lerp(c, float3(.42, .38, .31), saturate(dust) * .5); rough = lerp(rough, .95, saturate(dust) * .7);
bool metal = layer == 6.0 || layer == 8.0;
float rust = metal ? smoothstep(.62, .8, w.b * .6 + w.a * .5) * wear * RustAmount : 0.0;
c = lerp(c, float3(.30, .095, .035) * (.7 + .6 * w.r), saturate(rust) * .85);
// Old paint comes off in patches with a clear edge.
float peel = smoothstep(.0, .03, w.g * .7 + w.r * .5 - lerp(1.25, .55, saturate(PaintPeeling)));
c = lerp(c, c * .55 + float3(.10, .088, .07), peel * step(.01, PaintPeeling) * (up > .6 ? 0 : 1));
float burn = saturate(BurnAmount * (.45 + w.r * 1.1) * (up > .6 && WNrm.z > 0 ? .8 : saturate(.55 + w.a)));
c = lerp(c, float3(.024, .021, .022), burn * .9); rough = lerp(rough, .97, burn);
c = lerp(c, c * .45 + .4 * float3(.42, .37, .30), saturate(DamageAmount) * smoothstep(.55, .75, w.b) * .8);
c *= lerp(float3(.36, .34, .42), float3(1, 1, 1), saturate((VC.a - .42) / .58));
// Worn, lighter edges: corners of the models carry high baked shading and a lighter tint already, this lifts them.
c *= 1.0 + EdgeWear * .25 * saturate((VC.a - .93) * 12.0);
float wet = saturate(LocalWet);
c *= lerp(1.0, .66, wet); rough = lerp(rough + grime * .1, rough * .26, wet);
return float4(c, saturate(rough));
