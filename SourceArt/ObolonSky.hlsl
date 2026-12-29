// Obolon | painted sky: clouds in three flat tones, stars, the moon with its phase. UE 5.5 Custom node of M_ObolonSky (Tools/Env/UE_Sky.py).
// Everything is drawn before the ink. Colours come from the city clock (UObolonSky): the same curves move the sun, the fog and these clouds.
// Air and Around: luminance of the atmosphere in this direction and on the average, straight from SkyAtmosphere.
float3 d = normalize(Dir);
float up = d.z;
float3 color = Air;
// Warm band low over the side where the sun goes down or comes up.
float side = saturate(dot(normalize(d.xy + 1e-5), normalize(SunDir.xy + 1e-5)) * .5 + .5);
color += Glow.rgb * exp(-abs(up) * 3.4) * (.22 + .78 * side * side * side);

// Clouds hang on two flat ceilings; near the horizon they crowd together.
float open = smoothstep(-.005, .05, up);
float2 flat = d.xy / (max(up, 0.) + .13);
float2 a = flat * .115 + Wind.xy, b = flat * .115 * .63 + Wind.xy * .41 + Seed.xy;
float2 toSun = normalize(lerp(MoonDir.xy, SunDir.xy, Day) + 1e-5) * .016;
float body = .5 * Clouds.Sample(CloudsSampler, a).r + .5 * Clouds.Sample(CloudsSampler, b).a;
float behind = .5 * Clouds.Sample(CloudsSampler, a + toSun).r + .5 * Clouds.Sample(CloudsSampler, b + toSun * .63).a;
float curls = (Clouds.Sample(CloudsSampler, a * 4.1 + Wind.xy * .7).g - .5) * .16 + (Clouds.Sample(CloudsSampler, a * 9.7 + .21).g - .5) * .07;
float thick = body + curls - Cover.x;
float low = smoothstep(0., .018, thick) * open;
// Three tones with a dry edge: the side turned to the light, the middle, the belly.
float tone = .56 + (body - behind) * 9. - smoothstep(.02, .3, thick) * .34 * Cover.y + curls * .9;
float lit = smoothstep(.60, .635, tone), mid = smoothstep(.33, .365, tone);
float3 soft = Around * Middle.rgb + Bright.rgb * .32, cloud = lerp(Around * Shade.rgb + Bright.rgb * Shade.w, lerp(soft, Around * Middle.rgb + Bright.rgb, lit), mid);
// High streaks: thin, one tone.
float2 c = float2(flat.x * .8 + flat.y * .6, flat.y * .8 - flat.x * .6) * float2(.030, .085) + Wind.zw + Seed.zw;
float high = smoothstep(Cover.z, Cover.z + .16, Clouds.Sample(CloudsSampler, c).b) * .5 * open;

// Stars turn round the pole of Kyiv's sky; a cell of the folded sphere holds one star.
float3 night = 0;
float dark = Night * smoothstep(.0, .22, up);
if (dark > .001)
{
    float3 pole = float3(0, -.64, .768), s = d * cos(Turn) + cross(pole, d) * sin(Turn) + pole * dot(pole, d) * (1. - cos(Turn));
    float3 o = s / (abs(s.x) + abs(s.y) + abs(s.z));
    float2 f = o.z < 0. ? (1. - abs(o.yx)) * float2(o.x < 0. ? -1. : 1., o.y < 0. ? -1. : 1.) : o.xy;
    float2 cell = floor((f * .5 + .5) * 64.);
    float4 t = Stars.Load(int3(clamp(cell, 0., 63.), 0));
    float2 g = (cell + t.rg) / 64. * 2. - 1.;
    float3 q = float3(g, 1. - abs(g.x) - abs(g.y));
    if (q.z < 0.) q.xy = (1. - abs(q.yx)) * float2(q.x < 0. ? -1. : 1., q.y < 0. ? -1. : 1.);
    float size = t.b > .8 ? .0021 : t.b > .45 ? .0015 : .0011;
    float star = step(.05, t.b) * (1. - smoothstep(size * .55, size, length(cross(normalize(q), s)))) * step(0., dot(normalize(q), s));
    night = lerp(float3(1., .82, .62), float3(.68, .82, 1.), t.a) * star * (.35 + t.b) * StarLight * dark;
}
color += night;

// One sun and one moon, both where their light comes from.
float3 discs = 0;
float sunOff = length(cross(d, SunDir)), sunDisc = (1. - smoothstep(.0135, .0150, sunOff)) * step(0., dot(d, SunDir)) * smoothstep(-.02, .0, up);
color = lerp(color, SunDisc.rgb, sunDisc);
float3 east = normalize(cross(float3(0, 0, 1), MoonDir)), top = cross(MoonDir, east);
float2 m = float2(dot(d, east), dot(d, top)) / .0175;
float r2 = dot(m, m), moonDisc = (1. - smoothstep(.93, 1.0, r2)) * step(0., dot(d, MoonDir)) * MoonDisc.a;
if (moonDisc > .001)
{
    float3 n = float3(m, sqrt(max(0., 1. - r2)));
    float day = smoothstep(-.04, .04, n.x * sin(Phase) - n.z * cos(Phase));
    float spots = smoothstep(.55, .62, Clouds.Sample(CloudsSampler, m * .11 + .3).r);
    color = lerp(color, lerp(Air * 1.25, MoonDisc.rgb * (1. - .22 * spots), day), moonDisc);
}
// A soft ring of light round the moon on the clouds and the air.
color += MoonDisc.rgb * MoonDisc.a * .05 * exp(-length(d - MoonDir) * 9.);

color = lerp(color, soft, high * (1. - low));
// Dull weather: a flat sheet over the whole ceiling, so no blue and no sun looks through the holes between the clouds.
color = lerp(color, Around * lerp(Shade.rgb, Middle.rgb, .55) + Bright.rgb * Shade.w, Cover.w * open);
// The edge of a cloud near the light glows through.
cloud += SunDisc.rgb * .02 * exp(-sunOff * 6.) * step(0., dot(d, SunDir)) * (1. - smoothstep(0., .12, thick)) * Day;
color = lerp(color, cloud, low);
// The distance takes the clouds into the haze of the horizon.
// Whole: the tint of the hour over everything.
return max(0., lerp(color, Haze.rgb, Haze.a * exp(-max(up, 0.) * 11.)) * Whole.rgb);
