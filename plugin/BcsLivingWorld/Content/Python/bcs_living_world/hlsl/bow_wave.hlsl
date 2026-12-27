// Look of the sheet of water at the bow: clear where it climbs the hull, torn at its edge, white where it has tipped over.
// In: Uv, Side, Size, Tall, HullShape, HullSpan and HullLean as in bow_wpo.hlsl, Course (direction of the ship), Eyeward (to the camera), Flow (way of the ship in cm, wrapped, 1 / size of the pattern in cm, how much foam, how much of it by an impact right now), Foam, Depth (cm), Deep (color of deep water)
// Out: base color, Rough, WorldNormal, Cover (opacity before the dither)
float Back = Size.z * Uv.x * lerp(0.35, 1.0, Uv.x);
float2 Up = Side > 0.0 ? Tall.xz : Tall.yw;
float High = Up.x;
float X = Bow.Stem(HullShape, HullShapeSampler, -HullLean.x, HullSpan) - Back;
float Flare = max(Bow.Skin(HullShape, HullShapeSampler, X, High * Bow.Rise(Back, Size), Side, HullLean, HullSpan) - Bow.Skin(HullShape, HullShapeSampler, X, 0.0, Side, HullLean, HullSpan), 0.0);
float2 Here = Bow.Section(Back, Uv.y, Up, Flare, Size);
// The real shape with its lumps, or the light would not fit to what one sees
float2 Down = Bow.Surface(Foam, FoamSampler, Back, min(Uv.y + 0.04, 1.0), Side, Up, Flare, Size, Flow) - Bow.Surface(Foam, FoamSampler, Back, max(Uv.y - 0.04, 0.0), Side, Up, Flare, Size, Flow);
float Reach = max(Size.z / 160.0, 20.0);
float2 Along = (Bow.Surface(Foam, FoamSampler, Back + Reach, Uv.y, Side, Up, Flare, Size, Flow) - Bow.Surface(Foam, FoamSampler, max(Back - Reach, 0.0), Uv.y, Side, Up, Flare, Size, Flow)) / (Reach + min(Back, Reach));
// Away from the hull everywhere, also where the sheet climbs it
float3 N = cross(float3(0.0, Down), float3(-1.0, Along));
N = normalize(float3(N.x, N.y, N.z) + float3(0.0, 0.001, 0.001));
N = normalize(float3(N.x, max(N.y, 0.12), max(N.z, -0.15)));
float Way = Back / Size.y;
float2 Q = Bow.Pattern(Back, Uv.y, Up, Size, Flow);
float Level = clamp(log2(max(Depth * 0.0007 * Flow.y * 512.0, 0.001)), 0.0, 6.0);
float4 Large = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(0.5, 0.8) + Side * 0.23, Level);
float4 Fine = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(1.0, 2.1) + 0.37, Level + 0.5);
float4 Tiny = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(3.1, 4.7) + 0.71, Level + 1.7);
float Torn = Large.a * 0.5 + Fine.a * 0.3 + Tiny.a * 0.2;
float Lines = Fine.r * 0.6 + Tiny.r * 0.4;
// It breaks first at its edge, behind the crest everywhere
float Edge = 1.0 - saturate(abs(Uv.y - 0.42) / lerp(0.10, 0.45, Lw.Soft(0.5, 1.4, Way)));
float Broken = saturate(Lw.Soft(0.85, 1.6, Way) * lerp(0.55, 1.0, Edge) + Edge * Lw.Soft(0.3, 1.0, Way) * 0.85 + max(Flow.w * 0.5, 0.42 * saturate(Up.y - 1.0) * Lw.Soft(0.15, 0.8, Way))) * saturate(Flow.z);
// Between the hull and the ridge the water is dark again, but water that is thrown far out leaves foam up to the hull
Broken *= lerp(1.0, Lw.Soft(0.10, 0.36, Uv.y), Lw.Soft(1.2, 1.9, Way) * (1.0 - 0.85 * saturate(Up.y - 1.0)));
float White = Lw.Soft(0.40, 0.92, Broken * 1.2 + (Torn - 0.5) * 2.0 + (Lines - 0.35) * 0.7);
// Thin threads in the clear part
White = max(White, Lw.Soft(0.30, 0.75, Lines + (Torn - 0.5)) * 0.3 * Lw.Soft(0.3, 1.0, Way) * saturate(Flow.z));
float Rag = lerp(Lw.Soft(0.0, 0.14, Uv.y + (Torn - 0.55) * 0.35), 1.0, 0.8 * saturate(Up.y - 1.0) * Lw.Soft(1.0, 1.7, Way)) * Lw.Soft(0.99, 0.82, Uv.y + (Torn - 0.5) * 0.3);
float Ends = Lw.Soft(0.0, 0.03, Uv.x) * Lw.Soft(1.0, 0.72, Uv.x + (Torn - 0.5) * 0.5);
// Where it meets the sea, clear water runs out softly
Rag *= lerp(Lw.Soft(-5.0, 0.16 * High, Here.y), 1.0, White);
Cover = saturate(lerp(0.92, 1.0, White) * Rag * Ends * Lw.Soft(12.0, 45.0, High));
Rough = lerp(0.07, 0.78, White);
// Foam is lumpy, clear water has small ripples
float2 Bump = (float2(Large.a + Fine.a, Fine.g + Tiny.g) - 1.0) * lerp(0.25, 0.8, White);
N = normalize(N + float3(Bump.x, 0.0, Bump.y) * 0.6);
// Light goes through foam and comes out everywhere, it has no dark side
N = normalize(lerp(N, float3(0.0, 0.35, 0.94), 0.45 * White));
float2 Right = float2(-Course.y, Course.x);
WorldNormal = float3(Course.xy * N.x + Right * (N.y * Side), N.z);
// The sheet is seen from both sides
WorldNormal *= lerp(sign(dot(WorldNormal, Eyeward) + 0.0001), 1.0, step(0.5, White));
float3 Snow = float3(0.50, 0.55, 0.58) * lerp(0.30, 1.0, Lw.Soft(0.25, 0.80, Fine.a * 0.45 + Tiny.a * 0.35 + Large.a * 0.20 + (Lines - 0.35) * 0.4));
// Thrown out it is spread thinner, so it does not shine as one white area
Snow *= lerp(1.0, 0.78, saturate(Up.y - 1.0));
// Clear water stays dark, only at its edge, where it is thin, some light comes through
return lerp(lerp(Deep, sqrt(Deep) * 0.3, 0.35) * (0.28 + 0.45 * Edge), Snow, White);
