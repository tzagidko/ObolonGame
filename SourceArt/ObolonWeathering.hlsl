// Obolon | Stage 1 wear. Body of the Custom node in the city materials, built by Tools/UE_Stage1Materials.py.
// Docs/Art/MaterialSystem.md describes the inputs, the vertex alpha code and the window tables.
// Kind: 1-7 facades P01-P07, 8 Panels, 9 Glass, 10 Asphalt, 11 Walls and roofs.
// Vertex alpha: state * 64 + seed (state 0 faded, 1 worn, 2 heavily damaged). 192-255 = no data, treated as worn.
// Returns float4(base colour, roughness).
struct ObolonWear
{
    float Hash(float2 p) { return frac(sin(dot(p, float2(127.1, 311.7))) * 43758.5453); }
    // Look of one window: tile of T_WindowStates, or -1 for the intact glass of the base texture.
    int Pick(float2 id, float seed, float state, float damage)
    {
        // Order: intact, dirty, sooted, cracked, cracked 2, broken, frame only, boards, boards cross, boards diagonal,
        // plywood, metal sheet, tarp, bricked, burned, film, cardboard. Each row sums to 1.
        const float P0[17] = {.60, .20, .05, .04, .02, .00, .00, .01, .00, .00, .01, .00, .01, .00, .00, .03, .03};
        const float P1[17] = {.30, .18, .08, .07, .04, .05, .03, .04, .03, .02, .03, .02, .03, .01, .02, .03, .02};
        const float P2[17] = {.08, .07, .08, .07, .05, .12, .10, .08, .06, .05, .05, .05, .03, .03, .06, .01, .01};
        const int TILE[17] = {-1, 7, 8, 4, 15, 5, 6, 0, 1, 12, 2, 3, 9, 10, 11, 13, 14};
        float h1 = Hash(id + seed * 91.7);
        float h2 = Hash(id * 1.7 + seed * 13.1 + 5.3);
        float acc = 0;
        int v = 0;
        [loop] for (int i = 0; i < 17; i++)
        {
            acc += state < .5 ? P0[i] : (state < 1.5 ? P1[i] : P2[i]);
            if (h1 < acc) { v = i; break; }
        }
        if (v >= 3 && h2 > damage) v = 0; // DamageAmount below 1 turns damaged windows back to intact ones
        return TILE[v];
    }
    float Burn(int tile, float h) { return tile == 11 ? 1.0 : (tile == 8 ? .45 : ((tile == 5 || tile == 6) && h < .35 ? .7 : 0.0)); }
};
ObolonWear W;
float3 col = Base;
float rough = Rough;
int kind = (int)round(Kind);
float code = round(saturate(VA) * 255.0);
bool legacy = code >= 192.0;
float state = legacy ? 1.0 : floor(code / 64.0);
float seed = legacy ? W.Hash(floor(WPos.xy / 6400.0) + .5) : fmod(code, 64.0) / 64.0;
float k = state < .5 ? .3 : (state < 1.5 ? .65 : 1.0);
float3 ink = float3(.012, .01, .016);
float3 soot = float3(.022, .018, .015);
float3 concrete = float3(.34, .32, .29);
float3 rust = float3(.30, .11, .035);
float wet = saturate(Wetness);
float2 o = float2(seed * 3.7, seed * 5.3);
// Centimetres in one pixel: thin ink edges, seams and rebar fade out before they get thinner than a pixel, otherwise they shimmer.
float cm = Parameters.ScreenPosition.w * 2.0 / max(abs(ResolvedView.ViewToClip[1][1]) * ResolvedView.ViewSizeAndInvSize.y, 1.0);
float fine = saturate(1.6 - cm / 6.0);
float3 tint = 1.0 + (float3(W.Hash(float2(seed, 1.0) * 7.1), W.Hash(float2(seed, 2.0) * 3.3), W.Hash(float2(seed, 3.0) * 5.7)) - .5) * .14 * ColorVariation;

if (kind == 10)
{
    // Asphalt. UV: along the road and across it, 0.2 per metre (Tools/build.py strip()).
    float2 m = WPos.xy / 100.0;
    float4 a1 = Texture2DSample(Weather, WeatherSampler, m / 9.0);
    float4 a2 = Texture2DSample(Weather, WeatherSampler, m / 45.0 + .37);
    float4 a3 = Texture2DSample(Weather, WeatherSampler, m / 70.0 + .61);
    rough *= Wet;
    col = lerp(col, col * float3(.8, .79, .82), a1.r * DirtAmount * .6);
    col = lerp(col, ink * 4.0, a1.g * CrackAmount * .75);
    // Rectangular patches along the road (2.6 x 1.4 m blocks), only in worn stretches, with a tar seam.
    float lat = UV.y * 5.0, along = UV.x * 5.0;
    float laneRow = floor(lat / 1.4), shift = W.Hash(float2(laneRow, 31.0)) * 2.6;   // each lane row has its own block phase
    float2 q = float2(floor((along + shift) / 2.6), laneRow), f = float2(frac((along + shift) / 2.6), frac(lat / 1.4));
    float worn = smoothstep(.45, .6, a2.r);
    float patch = W.Hash(q + 17.0) < .22 * worn * SurfaceWear ? 1.0 : 0.0;
    float edge = min(min(f.x, 1.0 - f.x) * 2.6, min(f.y, 1.0 - f.y) * 1.4);
    col = lerp(col, col * float3(.6, .6, .66), patch);
    col = lerp(col, ink * 3.0, patch * (edge < .06 ? .8 : 0.0) * fine);
    float pot = a3.b * DamageAmount * worn;
    col = lerp(col, float3(.02, .02, .025), pot);
    float ghost = (abs(lat) < .07 && frac(along / 6.0) < .4) ? smoothstep(.35, .6, a1.r) * .3 * SurfaceWear : 0.0;
    col = lerp(col, float3(.62, .61, .56), ghost);
    float puddle = smoothstep(.66 - .16 * wet, .70 - .16 * wet, a3.r) * wet;
    col *= lerp(1.0, .6, wet * .6 + puddle * .4);
    rough = lerp(rough, .22, wet * .6);
    rough = lerp(rough, .04, puddle);
    return float4(col, saturate(rough));
}

col *= tint;
col = lerp(col, dot(col, float3(.3, .59, .11)) * float3(1.03, 1.0, .95), saturate(SurfaceWear * (.08 + .16 * k)));
if (state < .5) col = lerp(col, float3(.85, .82, .76), .07 * SurfaceWear);

if (kind == 11)
{
    // Plain walls and roofs: no UV contract, so the masks are projected in world space.
    float3 n = normalize(WNrm);
    bool roof = abs(n.z) > .7;
    float2 t = normalize(float2(-n.y, n.x) + 1e-4);
    float2 m = (roof ? WPos.xy : float2(dot(WPos.xy, t), -WPos.z)) / 100.0;
    float4 w1 = Texture2DSample(Weather, WeatherSampler, m / 14.0 + o);
    float4 w2 = Texture2DSample(Weather, WeatherSampler, m * float2(1.0 / 7.0, 1.0 / 28.0) + o.yx);
    float4 w4 = Texture2DSample(Weather, WeatherSampler, m / 3.5 + o * 1.3);
    float grime = w1.r * DirtAmount * (.2 + .4 * k);
    col = lerp(col, col * float3(.66, .62, .58), grime);
    float streak = roof ? 0.0 : w2.a * DirtAmount * (.25 + .5 * k);
    col *= 1.0 - .35 * streak;
    col = lerp(col, ink, w4.g * CrackAmount * (.1 + .4 * k) * .7);
    col = lerp(col, concrete * 1.25, w4.b * SurfaceWear * k * .8);
    if (roof)
    {
        // Bitumen repairs on flat roofs.
        float2 c = floor(m / 3.0), f = frac(m / 3.0);
        if (W.Hash(c + seed * 7.0) < .18 * k * SurfaceWear)
        {
            float e = min(min(f.x, 1.0 - f.x), min(f.y, 1.0 - f.y));
            col = lerp(float3(.045, .045, .05), ink, e < .03 ? fine : 0.0);
        }
    }
    col *= lerp(1.0, .66, wet * (.55 + .45 * saturate(streak * 2.0)));
    rough = lerp(rough, .22, wet * .75);
    return float4(col, saturate(rough + grime * .1));
}

// Facades in the UV contract of Tools/materials.py: one 128 px section = one bay x one storey, V grows downward.
float2 s = UV * 4.0;
float2 cell = floor(s);
float2 px = frac(s) * 128.0;
float column = floor(frac(UV.x) * 4.0);
float L, T, R, B, pL, pT, pR, pB; // window opening (ink frame) and pane, in section pixels
if (kind <= 7)
{
    const float LEFT[7] = {17, 26, 23, 31, 12, 19, 30};
    const float TOP[7] = {20, 15, 27, 14, 13, 17, 22};
    const float BOTTOM[7] = {86, 96, 84, 106, 98, 100, 89};
    float lf = LEFT[kind - 1], tp = TOP[kind - 1], bt = BOTTOM[kind - 1];
    float rt = 127.0 - lf + (kind == 7 ? 10.0 : 0.0);
    if (kind == 6 && fmod(column, 2.0) > .5) { lf -= 9.0; rt += 9.0; }
    L = lf - 3.0; R = rt + 5.0; T = tp - 3.0; B = bt + 5.0;
    pL = lf + 6.0; pR = rt - 4.0; pT = tp + 6.0; pB = bt - 4.0;
}
else
{
    bool balcony = kind == 8 && abs(column - 2.0) < .5;
    float l = kind == 9 ? 4.0 : (balcony ? 5.0 : 24.0);
    float t = kind == 9 ? 8.0 : (balcony ? 14.0 : 24.0);
    float b = kind == 9 ? 118.0 : (balcony ? 84.0 : 90.0);
    L = l - 3.0; R = 132.0 - l; T = t - 3.0; B = b + 4.0;
    pL = l + 4.0; pR = 125.0 - l; pT = t + 4.0; pB = b - 3.0;
}
bool inOpen = px.x >= L && px.x < R && px.y >= T && px.y < B;
bool inPane = px.x >= pL && px.x < pR && px.y >= pT && px.y < pB;
float wall = inOpen ? 0.0 : 1.0;
float2 face = floor(WNrm.xy * 1.5 + .5) * 17.0; // sides of one building get different window patterns
int tile = W.Pick(cell + face, seed, state, DamageAmount);
int below = W.Pick(cell + float2(0, 1) + face, seed, state, DamageAmount);

float4 w1 = Texture2DSample(Weather, WeatherSampler, UV * .5 + o);
float4 w2 = Texture2DSample(Weather, WeatherSampler, UV * float2(1.0, .25) + o.yx);
float4 w3 = Texture2DSample(Weather, WeatherSampler, UV * .11 + o * 2.0);
float4 w4 = Texture2DSample(Weather, WeatherSampler, UV * 1.2 + o.yx * 1.3);
float4 w5 = Texture2DSample(Weather, WeatherSampler, UV * .18 + o * 1.7 + .5);

float grime = w1.r * DirtAmount * (.2 + .4 * k);
col = lerp(col, col * float3(.66, .62, .58), grime);
float streak = w2.a * DirtAmount * (.25 + .5 * k);
col *= 1.0 - .35 * streak;
col = lerp(col, ink, w4.g * CrackAmount * (.2 + .65 * k) * wall * .8);
col = lerp(col, concrete * 1.25, w4.b * SurfaceWear * k * wall * .85);

// Plaster repair beside or under the window, with an ink edge.
if (!inOpen && W.Hash(cell * 3.1 + seed * 17.0 + face) < .16 * k * SurfaceWear)
{
    bool side = W.Hash(cell * 5.3 + seed) < .5;
    float2 lo = side ? float2(4.0, T + 4.0) : float2(L + 6.0, B + 8.0);
    float2 hi = side ? float2(max(8.0, L - 5.0), B - 4.0) : float2(R - 6.0, 122.0);
    if (hi.x - lo.x > 6.0 && hi.y - lo.y > 6.0 && all(px >= lo) && all(px < hi))
    {
        float e = min(min(px.x - lo.x, hi.x - px.x), min(px.y - lo.y, hi.y - px.y));
        float3 plaster = lerp(float3(.55, .52, .46), float3(.42, .45, .44), W.Hash(cell + 9.0));
        col = lerp(plaster * (.92 + .1 * w4.r), ink, e < 1.6 ? fine : 0.0);
    }
}

// Rust streaks from the sill down.
if (px.y >= B && px.x >= L && px.x < R)
{
    float d = (px.y - B) / max(1.0, 128.0 - B + 24.0);
    col = lerp(col, rust, saturate(w2.a * RustAmount * (.35 + .65 * k) * saturate(1.0 - d) * 1.4));
}

// Window state.
if (tile >= 0 && inOpen)
{
    bool paneTile = (tile >= 4 && tile <= 8) || tile >= 13;
    if (!paneTile || inPane)
    {
        float2 lo = paneTile ? float2(pL, pT) : float2(L, T);
        float2 size = paneTile ? float2(pR - pL, pB - pT) : float2(R - L, B - T);
        float2 luv = saturate((px - lo) / size);
        float2 tuv = (float2(fmod((float)tile, 4.0), floor(tile / 4.0)) + luv) * .25;
        float2 g = 128.0 / size; // 4 sections per UV, 128 px each, a quarter of the atlas per tile
        float4 c = Texture2DSampleGrad(Windows, WindowsSampler, tuv, ddx(UV) * g, ddy(UV) * g);
        col = lerp(col, c.rgb, c.a);
        rough = lerp(rough, paneTile && tile != 7 && tile != 8 ? .3 : .85, c.a);
    }
}

// Soot above burned windows: from this section's window, and from the window of the storey below.
float cx = (L + R) * .5, hw = (R - L) * .5;
float burnOwn = W.Burn(tile, W.Hash(cell + 3.7 + seed));
float burnBelow = W.Burn(below, W.Hash(cell + float2(0, 1) + 3.7 + seed));
if (burnOwn > 0 && px.y < T)
{
    float up = T - px.y;
    float v = saturate(1.0 - abs(px.x - cx) / (hw * (1.0 + up / 70.0))) * saturate(1.0 - up / 90.0);
    col = lerp(col, soot, saturate(v * 1.6 * burnOwn * BurnAmount) * (.75 + .25 * w1.r));
}
if (burnBelow > 0 && px.y >= B)
{
    float up = 128.0 - px.y + 20.0;
    float v = saturate(1.0 - abs(px.x - cx) / (hw * (1.0 + up / 70.0))) * saturate(1.0 - up / 90.0);
    col = lerp(col, soot, saturate(v * 1.6 * burnBelow * BurnAmount) * (.75 + .25 * w1.r));
}

// Large damaged areas with exposed concrete, rebar and an ink rim. Mostly on heavily damaged buildings.
float th = (state > 1.5 ? .60 : (state > .5 ? .80 : 2.0)) + (1.0 - DamageAmount) * .3;
float n = w3.r * .8 + w4.b * .2;
float zone = smoothstep(th, th + .015, n);
float rim = smoothstep(th - .02, th, n) - zone;
float3 hole = inOpen ? float3(.015, .017, .02) : concrete * (.75 + .45 * w4.b);
float rebar = (!inOpen && frac(UV.y * 32.0) < .09) ? fine * smoothstep(th + .03, th + .05, n) : 0.0;
col = lerp(col, hole, zone);
col = lerp(col, rust * .8, rebar);
col = lerp(col, ink, saturate(rim * 1.5));

// Fire marks, only on heavily damaged buildings.
float fire = smoothstep(.72, .80, w5.r) * BurnAmount * (state > 1.5 ? 1.0 : 0.0);
col = lerp(col, soot, fire * .85);

col *= lerp(1.0, .66, wet * (.55 + .45 * saturate(streak * 2.0)));
rough = lerp(rough, .22, wet * .75);
return float4(col, saturate(rough + grime * .1));
