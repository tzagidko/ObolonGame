// Obolon | tone of the drawing: value bands, colour, hatch and dots. UE 5.5 Custom node.
// PostProcessInput0 after the SDR tonemapper, deferred rendering. The pen lines are drawn earlier: ObolonInkLines.hlsl.
// Scene texture nodes deliberately carry all dependencies into the material translator.
float3 src = saturate(SceneRGB.rgb);
float2 uv = GetDefaultSceneTextureUV(Parameters,1);
float2 px = DepthTexel.xy;
// Depth trembles by half a pixel every frame (TSR jitter) and nothing smooths this pass: the edge of the sky is taken over five points.
float sky = smoothstep(300000.,850000.,ViewDepth.r)*.2;
sky += .2*(smoothstep(300000.,850000.,SceneTextureLookup(uv+float2(px.x,0),1,false).r)+smoothstep(300000.,850000.,SceneTextureLookup(uv-float2(px.x,0),1,false).r)
    +smoothstep(300000.,850000.,SceneTextureLookup(uv+float2(0,px.y),1,false).r)+smoothstep(300000.,850000.,SceneTextureLookup(uv-float2(0,px.y),1,false).r));
float lum = dot(src,float3(.262,.640,.098));
// Leaves and grass (Two Sided Foliage, id 6) are drawn already: only a part of the hatch stays on them.
float leaf = 1.-step(.5,abs(ShadingId.r-6.));
float steps = clamp(floor(Bands+.5),3.,12.);
float x = saturate((lum-.48)*1.09+.48)*steps;
float levels = (floor(x)+smoothstep(.36,.64,frac(x)))/steps;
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
return saturate(color);
