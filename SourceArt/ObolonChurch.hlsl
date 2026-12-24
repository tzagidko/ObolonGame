// Obolon | Stage 4: the church and the homes by the river. Body of the Custom node in M_Church, built by Tools/Landmarks/UE_ChurchMaterials.py.
// Docs/Art/Church.md describes the inputs. Kind: 1 plaster, 2 gold, 3 sheet roof, 4 stone and mouldings, 5 window, 6 metal, 7 door.
// UV0: walls and stone: metres along the wall, metres above the floor. Gold and roofs: number of the sheet round the dome, metres up.
// Windows: number of the pane + place in it. Vertex alpha: state * 64 + seed, as in ObolonWeathering.hlsl.
// Returns float4(base colour, roughness).
struct ObolonChurch
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    float Line(float d, float w, float aa) { return 1.0 - smoothstep(w, w + max(aa, 1e-4), d); }     // 1 on a line, d = distance to it
    float Edge(float m, float t, float w) { return saturate(1.0 - abs(m - t) / w); }                  // outline of a mask at level t
};
ObolonChurch W;
float3 col = Base;
float rough = .82;
int kind = (int)round(Kind);
float code = round(saturate(VA) * 255.0);
float state = code >= 192.0 ? 1.0 : floor(code / 64.0);
float seed = fmod(code, 64.0) / 64.0;
float k = (state < .5 ? .35 : (state < 1.5 ? .7 : 1.0));
float3 ink = float3(.012, .01, .016);
float3 rust = float3(.33, .115, .04);
float3 n = normalize(WNrm);
float3 p = WPos / 100.0;
float2 side = normalize(float2(-n.y, n.x) + 1e-4);
float2 m = abs(n.z) > .7 ? p.xy : float2(dot(p.xy, side), p.z);       // metres on the surface, for every kind
float2 o = float2(seed * 3.7, seed * 5.3);
float4 big = Texture2DSample(Weather, WeatherSampler, m / 19.0 + o);
float4 mid = Texture2DSample(Weather, WeatherSampler, m / 7.0 + o.yx);
float4 small = Texture2DSample(Weather, WeatherSampler, m / 2.6 + o * 1.3);
float4 run = Texture2DSample(Weather, WeatherSampler, float2(m.x / 4.0, -m.y / 17.0) + o.yx);
float wet = saturate(Wetness);
float2 aa = max(fwidth(UV), 1e-4);

if (kind == 1 || kind == 4)
{
    float h = UV.y;
    float low = saturate(1.0 - (h + (mid.r - .5) * 1.6) / 2.1);
    col *= .9 + .22 * big.r;
    col = lerp(col, dot(col, float3(.3, .59, .11)) * float3(1.08, 1.0, .9), .18 * k * Fade);
    if (kind == 1)
    {
        // Rain runs from under the belt and the cornice, plaster comes off in sheets with a drawn edge, bricks under it.
        float b1 = saturate(1.0 - (5.5 - h) / 2.9) * step(h, 5.55), b2 = saturate(1.0 - (10.65 - h) / 3.4) * step(h, 10.7);
        float drip = run.a * max(max(b1, b2), .25);
        col = lerp(col, col * float3(.42, .38, .4), drip * Dirt * (.5 + .5 * k));
        float loss = big.b * .55 + mid.b * .75 + low * .25;
        float level = lerp(.98, .52, saturate(Peel * k));
        float off = smoothstep(level, level + .02, loss);
        float2 b = float2(UV.x / .30, h / .105); b.x += .5 * fmod(floor(b.y), 2.0);
        float2 f = abs(frac(b) - .5);
        float joint = max(step(.44, f.x), step(.40, f.y));
        float3 brick = lerp(float3(.40, .135, .075), float3(.52, .235, .13), W.Hash(floor(b)));
        brick = lerp(brick, float3(.33, .28, .23), joint);
        col = lerp(col, brick * (.75 + .4 * small.r), off);
        col = lerp(col, ink, W.Edge(loss, level, .022) * .9 * step(.02, Peel));
        // Grey cement where someone repaired the wall.
        float2 c = floor(float2(UV.x / 2.3, h / 1.7)), g = frac(float2(UV.x / 2.3, h / 1.7));
        if (W.Hash(c + seed * 31.0) < .07 * Repair && off < .5)
        {
            float2 lo = .12 + .1 * float2(W.Hash(c + 3.0), W.Hash(c + 5.0)), hi = .7 + .22 * float2(W.Hash(c + 7.0), W.Hash(c + 9.0));
            float2 e2 = min(g - lo, hi - g) * float2(2.3, 1.7) + (small.r - .5) * .12;
            float e = min(e2.x, e2.y);
            if (e > 0.0) col = e < .03 ? ink : float3(.30, .29, .27) * (.85 + .3 * small.r);
        }
    }
    else
    {
        col = lerp(col, col * float3(.5, .46, .44), run.a * Dirt * .55 * k * (n.z < .5 ? 1.0 : .4));
        col = lerp(col, float3(.34, .33, .29), smoothstep(.6, .62, mid.b) * .7 * Peel * k);
        col = lerp(col, col * float3(.55, .5, .47), n.z < -.4 ? .6 : 0.0);
    }
    col = lerp(col, ink, small.g * Crack * (.25 + .6 * k) * .8);
    col = lerp(col, float3(.055, .045, .04), low * low * Dirt * .8);
    col = lerp(col, float3(.10, .125, .05), saturate(low * 1.3 - .35) * smoothstep(.45, .7, small.r) * .5 * Dirt);        // moss
    rough = .84;
}
else if (kind == 2 || kind == 3)
{
    // Sheets laid in rows with a shift; each is a little different, a few are lost and show the dark boards.
    bool laid = UV.x != 0.0 || UV.y != 0.0;
    float size = kind == 2 ? .52 : .95;
    float row = floor(UV.y / size), shift = .5 * fmod(row, 2.0);
    float2 c = float2(floor(UV.x * 2.0 + shift), row), f = float2(frac(UV.x * 2.0 + shift), frac(UV.y / size));
    float2 d = min(f, 1.0 - f) * float2(.5, size);
    float h1 = W.Hash(c + seed * 17.0), h2 = W.Hash(c * 1.7 + 4.1);
    float seam = laid ? max(W.Line(d.x, .012, aa.x * 1.5), W.Line(d.y, .012, aa.y * 1.5)) : 0.0;
    float tarnish = smoothstep(.35, .8, big.r * .6 + mid.r * .6);
    float ox = smoothstep(.52, .60, mid.b * .7 + big.r * .45) * k;
    if (laid) col *= .84 + .3 * h1;
    float shine = dot(n, normalize(float3(.45, -.35, .8)));               // painted light: two steps with an edge, seen from afar in any weather
    if (kind == 2)
    {
        col = lerp(col, float3(.20, .115, .035), tarnish * .55 * Dirt);
        col = lerp(col, float3(.105, .17, .135), ox * .8 * Rust);
        col *= .72 + .24 * step(.12, shine) + .26 * step(.62, shine) + .22 * step(.9, shine);
        col = lerp(col, float3(.95, .70, .30), (laid ? W.Line(abs(d.y - .03), .006, aa.y) : 0.0) * .5);
        rough = lerp(.36, .8, saturate(tarnish * .5 + ox));
    }
    else
    {
        col *= .8 + .22 * step(.1, shine) + .2 * step(.7, shine);
        col = lerp(col, rust * (.7 + .6 * small.r), smoothstep(.55, .63, mid.b * .8 + run.a * .35) * Rust * k * .85);
        col = lerp(col, col * float3(.6, .58, .58), run.a * Dirt * .5);
        rough = .62;
    }
    float gone = laid ? step(h2, .03 * Peel * k) : 0.0;
    col = lerp(col, float3(.045, .033, .028) * (1.0 + step(.8, frac(UV.y / size * 5.0))), gone);
    col = lerp(col, ink, max(seam, gone * step(min(d.x, d.y), .03)) * .85);
    rough = lerp(rough, .9, gone);
}
else if (kind == 5)
{
    // Old glass: every pane has its own dirt, some are cracked, all have a painted glint.
    float2 c = floor(UV), f = frac(UV);
    float h1 = W.Hash(c + floor(p.xy / 3.0) + seed * 9.0), h2 = W.Hash(c * 2.3 + floor(p.xy / 3.0) + 1.7);
    col *= .55 + .6 * h1;
    float glint = step(frac((f.x + f.y * .6) * .75 + h2), .16) * step(.35, h2);
    col = lerp(col, float3(.42, .55, .58), glint * .45);
    float2 e = min(f, 1.0 - f);
    float dust = saturate(small.r * 1.1 - min(e.x, e.y) * 1.6 + (1.0 - f.y) * .35);
    col = lerp(col, float3(.27, .235, .19), saturate(dust) * Dirt * (.35 + .5 * k));
    rough = lerp(.12, .75, saturate(dust * k + .1));
    if (h2 < .22 * Crack * k)
    {
        float2 q = f - float2(.3 + .4 * h1, .3 + .4 * frac(h1 * 7.0));
        float a = atan2(q.y, q.x) / 6.2832 * 9.0 + h1 * 5.0, r = length(q);
        float ray = abs(frac(a + .15 * sin(r * 19.0)) - .5) * r * 1.4;
        float web = max(W.Line(.5 * r * 1.4 - ray, .008, .012), W.Line(abs(r - .17 - .03 * sin(a * 6.2832)), .006, .01));
        col = lerp(col, float3(.62, .68, .68), web * .8);
    }
}
else
{
    // Iron and painted doors: rust from below and from the joints, scratches, runs.
    float r = saturate(mid.b * .9 + run.a * .45 + small.r * .2 - lerp(.75, .42, k));
    float spot = smoothstep(.02, .06, r);
    col *= .85 + .3 * small.r;
    col = lerp(col, rust * (.55 + .8 * small.r), spot * Rust);
    col = lerp(col, ink, W.Edge(r, .04, .03) * .5 * Rust);
    if (kind == 7) col = lerp(col, float3(.09, .06, .045), saturate(1.0 - UV.y / 1.4) * .5 * Dirt);
    rough = lerp(.5, .85, spot);
}

col *= lerp(1.0, .68, wet * (kind == 5 ? .2 : .8));
rough = lerp(rough, .2, wet * .75);
return float4(max(col, 0.0), saturate(rough));
