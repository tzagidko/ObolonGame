// Obolon | windows of closed buildings: an opaque pane that shows a room behind it (interior mapping), curtains, boards or a dark hole.
// UV = position on the pane in metres from its lower left corner, S.x = kind (0 = by chance, else kind + .5 of 8), S.y = own number of the window 0..1,
// VC.rg = size of the pane in units of 8 m. Returns colour and roughness.
float2 size = max(VC.rg * 8.0, .3);
float2 p = saturate(UV / size);
float h = frac(sin(dot(float3(S.y * 91.7, Rnd * 37.3, .731), float3(12.9898, 78.233, 37.719))) * 43758.5453);
float h2 = frac(h * 57.31 + .13), h3 = frac(h * 113.7 + .37), h4 = frac(h * 311.1 + .61);
float kind = S.x > .01 ? floor(S.x * 8.0) : (h < .40 ? 0.0 : h < .66 ? 1.0 : h < .80 ? 2.0 : h < .90 ? 3.0 : 4.0);
// How many centimetres one pixel covers here. A pattern finer than two pixels only shimmers: it melts into its middle tone.
float cm = Parameters.ScreenPosition.w * 2.0 / max(abs(ResolvedView.ViewToClip[1][1]) * ResolvedView.ViewSizeAndInvSize.y, 1.0);
float fine = saturate(2.0 - cm / 4.0);
// View ray in the frame of the wall.
float3 N = normalize(WNrm), T = normalize(cross(float3(0, 0, 1), N)), V = normalize(-View);   // V points into the building
float3 d = float3(dot(V, T), V.z, max(.05, -dot(V, N)));
float depth = 3.2 + h2 * 2.0; float wide = max(size.x + 1.2 * h3, 2.6), tall = 2.7;
float3 a = float3((p.x - .5) * size.x, p.y * size.y + .85, 0);
float3 t3; t3.x = ((d.x > 0 ? wide * .5 : -wide * .5) - a.x) / (abs(d.x) < 1e-4 ? 1e-4 : d.x);
t3.y = ((d.y > 0 ? tall : 0.0) - a.y) / (abs(d.y) < 1e-4 ? 1e-4 : d.y); t3.z = depth / d.z;
float tt = min(t3.x, min(t3.y, t3.z)); float3 hit = a + d * tt;
float3 wall = lerp(lerp(float3(.42, .34, .24), float3(.26, .33, .32), step(.5, h2)), float3(.38, .27, .21), step(.8, h3));
float3 c = tt == t3.y ? (d.y > 0 ? float3(.40, .38, .34) : float3(.20, .13, .085)) : wall;
// A cupboard and a door frame drawn on the far wall, a stripe of light on the floor.
if (tt == t3.z) { float x = hit.x + (h3 - .5) * 2.0; c = abs(x - .7) < .5 && hit.y < 2.1 ? c * .42 : (x < -.3 && x > -1.5 && hit.y < 1.9 - h2 ? float3(.21, .12, .06) : c); }
float light = exp(-hit.z * .55) * .75 + .10;
c *= light * .55;
float rough = .12;
float fold = .5 + .5 * fine * sin(p.x * size.x * 34.0 + 2.0 * sin(p.x * size.x * 9.0));
float3 cloth = lerp(float3(.52, .46, .36), lerp(float3(.33, .15, .11), float3(.20, .29, .30), step(.5, h4)), step(.45, h2));
if (kind == 1.0) { float gap = .10 + .32 * h2; float side = abs(p.x - .5 + (h3 - .5) * .3); if (side > gap) c = cloth * (.34 + .34 * fold); }   // curtains drawn aside
if (kind == 2.0) { c = cloth * (.36 + .34 * fold) * (p.y < .06 * h4 ? .3 : 1.0); }                                                      // closed curtains
if (kind == 3.0) {                                                                                                                      // boarded up
    float n = floor(p.y * size.y / .19 + h2), v = frac(p.y * size.y / .19 + h2); float skew = frac(sin(n * 91.3 + h * 40.0) * 437.5);
    float gap = v < .06 + .08 * skew ? 1.0 : 0.0; float3 slit = c * .4; c = lerp(float3(.30, .21, .12), float3(.20, .14, .085), skew) * (.82 + .3 * frac(p.x * size.x * 3.0 + skew * 7.0) * .5 * fine); c = lerp(c, slit, fine > 0.0 ? gap * fine : .1); rough = gap > .5 ? .2 : .92; }
// Shards left in the frame, cracks drawn in ink.
float2 q = p - float2(.5 + (h3 - .5) * .4, .5 + (h4 - .5) * .3); float ang = atan2(q.y, q.x), rad = length(q * size / max(size.x, size.y)) * 2.0;
float spike = .55 + .35 * frac(sin(floor(ang * 2.6 + h * 9.0) * 127.1) * 43.7) - .5 * abs(frac(ang * 2.6 + h * 9.0) - .5);
if (kind == 4.0) { if (rad < spike) { c *= .55; rough = .95; } else if (rad < spike + .035) c = lerp(c, float3(.55, .58, .58), fine); }
else if (h4 < .22 && kind < 3.0) { float ray = abs(frac(ang * 1.6 + h * 5.0) - .5); if (ray < .012 / max(rad, .08) * .5) c = lerp(c, float3(.5, .53, .54), fine); }
// Dirt climbs from the lower edge, dust greys the glass.
float4 w = Texture2DSample(Weather, WeatherSampler, float2(WPos.x + WPos.y, -WPos.z) / 300.0);
float grime = kind == 4.0 && rad < spike ? 0.0 : saturate(smoothstep(.5, .85, w.a) * .55 + (1 - smoothstep(0, .35, p.y)) * .3);
c = lerp(c, float3(.17, .155, .13), grime * DirtAmount); rough = lerp(rough, .7, grime);
return float4(c, rough);
