// UE 5.5 Custom node. PostProcessInput0 after the SDR tonemapper, deferred rendering.
// Scene texture nodes deliberately carry all three dependencies into the material translator.
float3 src = saturate(SceneRGB.rgb);
float z = max(ViewDepth.r, 1.0);
float2 uv = GetDefaultSceneTextureUV(Parameters,1);
float2 px = DepthTexel.xy * clamp(InkWidth, 0.55, 3.0);
float4 dn = float4(
    SceneTextureLookup(uv+float2(px.x,0),1,false).r,
    SceneTextureLookup(uv-float2(px.x,0),1,false).r,
    SceneTextureLookup(uv+float2(0,px.y),1,false).r,
    SceneTextureLookup(uv-float2(0,px.y),1,false).r);
// Log-depth curvature suppresses lines on sloped streets and smooth silhouettes far away.
float4 dz = log2(max(dn,1.0)/z);
float contour = smoothstep(0.038,0.145,max(abs(dz.x+dz.y),abs(dz.z+dz.w)));
float fold = smoothstep(0.36,1.08,length(fwidth(WNormal.xyz)));
float lum = dot(src,float3(.262,.640,.098));
float sky = smoothstep(300000.,850000.,z);
float crease = smoothstep(.12,.36,fwidth(lum))*.52;
float farFade = lerp(1.,.38,smoothstep(9000.,64000.,z));
// Leaves and grass (Two Sided Foliage, id 6) have pen outlines in their own drawing: only a part of the lines and hatch stays on them.
float leaf = 1.-step(.5,abs(ShadingId.r-6.));
fold *= 1.-leaf; crease *= 1.-leaf; contour *= lerp(1.,FoliageInk,leaf);
float outline = saturate(max(contour,max(.74*fold,crease))*farFade*LineOpacity);
float steps = clamp(floor(Bands+.5),3.,12.);
float x = saturate((lum-.48)*1.09+.48)*steps;
float levels = (floor(x)+smoothstep(.40,.60,frac(x)))/steps;
float shade = lerp(lum,levels,.66*(1.-sky));
float3 color = shade+(src-lum)*Saturation;
float shadow = 1.-smoothstep(.14,.55,lum);
color += shadow*float3(.008,.018,.057)+smoothstep(.53,.96,lum)*float3(.046,.007,-.034);
float2 pos = Parameters.SvPosition.xy;
float h = frac((pos.x+.82*pos.y)*.148);
float crossH = frac((pos.y-.63*pos.x)*.17);
float lines = (1.-smoothstep(.045,.24,abs(h-.5)))*shadow;
lines += (1.-smoothstep(.08,.23,abs(crossH-.5)))*smoothstep(.76,.99,shadow)*.72;
float2 dots = frac(float2(pos.x+pos.y,pos.y-pos.x)/6.4)-.5;
float dotLayer = (1.-smoothstep(.08,.24,length(dots)))*.25*(1.-smoothstep(.48,.86,lum));
color *= (1.-saturate((lines+dotLayer)*Hatch*lerp(1.,FoliageHatch,leaf)*(1.-sky)));
float3 ink = float3(.045,.039,.085);
return lerp(saturate(color),min(color*.18+ink*.82,ink),outline);
