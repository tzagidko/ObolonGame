// Obolon | pen lines. UE 5.5 Custom node, post process material at Scene Color Before DOF:
// the lines are part of the picture that TSR (or TAA, FXAA) smooths, so they neither crawl nor break into steps.
// SceneRGB is linear light with the exposure already removed by the engine. The tone, bands and hatch are in ObolonInk.hlsl, after the tonemapper.
float3 src = max(SceneRGB.rgb, 0.0);
float z = max(ViewDepth.r, 1.0);
float2 uv = GetDefaultSceneTextureUV(Parameters, 1), uv0 = GetDefaultSceneTextureUV(Parameters, 14), uvn = GetDefaultSceneTextureUV(Parameters, 8);
float tall = max(ResolvedView.ViewSizeAndInvSize.y, 1.0);
// Drawn for 1080 lines: on a larger picture the pen is as thick as before.
float pen = clamp(InkWidth, 0.4, 3.0) * max(1.0, tall / 1080.0);
float2 px = DepthTexel.xy * pen;
// A drunk eye: the pen lines drift off the things they belong to, in slow waves. The picture under them stays sharp. At the border of the screen they are in place.
float2 seen = GetViewportUV(Parameters), rim = saturate(min(seen, 1.0 - seen) * 14.0), sea = float2(0, 0);
float when = fmod(ResolvedView.GameTime, 1000.0);
[branch] if (InkWave > 0.01)
{
    sea = InkWave * max(1.0, tall / 1080.0) * rim.x * rim.y * float2(sin(seen.y * 9.0 + when * 1.10) + 0.5 * sin(seen.y * 21.0 - when * 1.70 + seen.x * 5.0), 0.8 * sin(seen.x * 11.0 + when * 0.90 + 2.0) + 0.4 * sin(seen.x * 25.0 + when * 1.40));
    uv += sea * DepthTexel.xy; uv0 += sea * GetSceneTextureViewSize(14).zw; uvn += sea * GetSceneTextureViewSize(8).zw;
    z = max(SceneTextureLookup(uv, 1, false).r, 1.0);
}
float4 dn = float4(
    SceneTextureLookup(uv + float2(px.x, 0), 1, false).r,
    SceneTextureLookup(uv - float2(px.x, 0), 1, false).r,
    SceneTextureLookup(uv + float2(0, px.y), 1, false).r,
    SceneTextureLookup(uv - float2(0, px.y), 1, false).r);
// How many centimetres one pixel covers there. The nearest of the five, so that both sides of an edge agree. A scope brings the lines back.
float near = min(z, min(min(dn.x, dn.y), min(dn.z, dn.w)));
float cm = 2.0 * near / (max(abs(ResolvedView.ViewToClip[1][1]), 0.1) * tall);
// Log-depth curvature suppresses lines on sloped streets and smooth silhouettes far away.
float4 dz = log2(max(dn, 1.0) / z);
float contour = smoothstep(0.038, 0.145, max(abs(dz.x + dz.y), abs(dz.z + dz.w)));
// Folds and creases: this pixel against its right and lower neighbour. fwidth did the same in blocks of 2 x 2 pixels.
float3 n = WNormal.xyz;
[branch] if (InkWave > 0.01) n = SceneTextureLookup(uvn, 8, false).xyz;
float2 one = float2(1, 1) * max(1.0, floor(pen));
float2 tn = GetSceneTextureViewSize(8).zw * one, tc = GetSceneTextureViewSize(14).zw * one;
float3 nx = SceneTextureLookup(uvn + float2(tn.x, 0), 8, false).xyz - n, ny = SceneTextureLookup(uvn + float2(0, tn.y), 8, false).xyz - n;
float fold = smoothstep(0.36, 1.08, length(abs(nx) + abs(ny)));
// Brightness as the eye gets it after the tonemapper, near enough to find the same borders as before.
float3 w = float3(.262, .640, .098) * ResolvedView.PreExposure;
float3 mid = src;
[branch] if (InkWave > 0.01) mid = max(SceneTextureLookup(uv0, 14, false).rgb, 0);
float3 e = float3(dot(mid, w), dot(max(SceneTextureLookup(uv0 + float2(tc.x, 0), 14, false).rgb, 0), w), dot(max(SceneTextureLookup(uv0 + float2(0, tc.y), 14, false).rgb, 0), w));
float3 lum = pow(e / (e + .65), .4545);
float crease = smoothstep(.12, .36, abs(lum.y - lum.x) + abs(lum.z - lum.x)) * .52;
// Leaves and grass (Two Sided Foliage, id 6) have pen outlines in their own drawing: only a part of the lines stays on them.
float leaf = 1. - step(.5, abs(ShadingId.r - 6.));
fold *= 1. - leaf; crease *= 1. - leaf; contour *= lerp(1., FoliageInk, leaf);
// Far away the small drawing goes first (window frames, seams), silhouettes stay thin and pale.
float detail = 1. - smoothstep(DetailNear, DetailFar, cm);
contour *= lerp(1., FarLine, smoothstep(DetailNear * 2., DetailFar * 3.5, cm));
float outline = saturate(max(contour, max(.74 * fold, crease) * detail) * LineOpacity);
// Seeing double: a second, paler outline to the side of the first one.
[branch] if (InkDouble > 0.01)
{
    float2 off = max(1.0, tall / 1080.0) * rim.x * rim.y * float2(9.0 + 4.0 * sin(when * 0.70), 2.0 * sin(when * 1.10)), uvd = uv + off * DepthTexel.xy;
    float zd = max(SceneTextureLookup(uvd, 1, false).r, 1.0);
    float4 dd = float4(SceneTextureLookup(uvd + float2(px.x, 0), 1, false).r, SceneTextureLookup(uvd - float2(px.x, 0), 1, false).r, SceneTextureLookup(uvd + float2(0, px.y), 1, false).r, SceneTextureLookup(uvd - float2(0, px.y), 1, false).r);
    float4 dl = log2(max(dd, 1.0) / zd);
    outline = max(outline, saturate(InkDouble) * LineOpacity * smoothstep(0.038, 0.145, max(abs(dl.x + dl.y), abs(dl.z + dl.w))));
}
// Ink in the light of the scene; in the distance it takes the colour of the haze.
float3 ink = float3(.0042, .0036, .0088) * ResolvedView.OneOverPreExposure;
ink = min(lerp(ink + src * .02, src * .42, smoothstep(DetailFar, DetailFar * 5., cm)), src);
return lerp(src, ink, outline);
