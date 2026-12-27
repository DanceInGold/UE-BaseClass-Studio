// Look of the sheet of water at the bow: clear where it climbs the hull, torn at its edge, white where it has tipped over.
// In: Uv, Side, Size and Tall as in bow_wpo.hlsl, Course (direction of the ship), Eyeward (to the camera), Flow (way of the ship in cm, wrapped, 1 / size of the pattern in cm, how much foam, how much of it by an impact right now), Foam, Depth (cm), Deep (color of deep water)
// Out: base color, Rough, WorldNormal, Cover (opacity before the dither)
float Back = Size.z * Uv.x * lerp(0.35, 1.0, Uv.x);
float High = Side > 0.0 ? Tall.x : Tall.y;
float2 Here = Bow.Section(Back, Uv.y, High, Size);
float2 Down = Bow.Section(Back, min(Uv.y + 0.02, 1.0), High, Size) - Bow.Section(Back, max(Uv.y - 0.02, 0.0), High, Size);
float2 Along = (Bow.Section(Back + 25.0, Uv.y, High, Size) - Bow.Section(max(Back - 25.0, 0.0), Uv.y, High, Size)) / 50.0;
float3 A = float3(-1.0, Along), B = float3(0.0, Down);
float3 N = normalize(cross(A, B) + float3(0, 0.0001, 0));
if (N.y < 0.0 && Uv.y < 0.5) N = -N;
float Way = Back / Size.y;
float2 Q = Bow.Pattern(Back, Uv.y, High, Size, Flow);
float Level = clamp(log2(max(Depth * 0.0007 * Flow.y * 512.0, 0.001)), 0.0, 6.0);
float4 Large = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(0.5, 0.8) + Side * 0.23, Level);
float4 Fine = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(1.0, 2.1) + 0.37, Level);
float4 Tiny = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(3.1, 4.7) + 0.71, Level + 1.0);
float Torn = Large.a * 0.5 + Fine.a * 0.3 + Tiny.a * 0.2;
float Lines = Fine.r * 0.6 + Tiny.r * 0.4;
// It breaks first at its edge, behind the crest everywhere
float Edge = 1.0 - saturate(abs(Uv.y - 0.42) / lerp(0.10, 0.45, Lw.Soft(0.5, 1.4, Way)));
float Broken = saturate(Lw.Soft(0.85, 1.6, Way) * lerp(0.55, 1.0, Edge) + Edge * Lw.Soft(0.05, 0.9, Way) * 0.85 + Flow.w * 0.5) * saturate(Flow.z);
// Between the hull and the ridge the water is dark again
Broken *= lerp(1.0, Lw.Soft(0.10, 0.36, Uv.y), Lw.Soft(1.2, 1.9, Way));
float White = Lw.Soft(0.40, 0.92, Broken * 1.2 + (Torn - 0.5) * 2.0 + (Lines - 0.35) * 0.7);
// Thin threads in the clear part
White = max(White, Lw.Soft(0.30, 0.75, Lines + (Torn - 0.5)) * 0.5 * Lw.Soft(0.1, 0.7, Way) * saturate(Flow.z));
float Rag = Lw.Soft(0.0, 0.14, Uv.y + (Torn - 0.55) * 0.35) * Lw.Soft(0.99, 0.82, Uv.y + (Torn - 0.5) * 0.3);
float Ends = Lw.Soft(0.0, 0.03, Uv.x) * Lw.Soft(1.0, 0.72, Uv.x + (Torn - 0.5) * 0.5);
Cover = saturate(lerp(0.62, 1.0, White) * Rag * Ends * Lw.Soft(12.0, 45.0, High));
Rough = lerp(0.07, 0.78, White);
// Foam is lumpy, clear water has small ripples
float2 Bump = (float2(Large.a + Fine.a, Fine.g + Tiny.g) - 1.0) * lerp(0.25, 0.8, White);
N = normalize(N + float3(Bump.x, 0.0, Bump.y) * 0.6);
float2 Right = float2(-Course.y, Course.x);
WorldNormal = float3(Course.xy * N.x + Right * (N.y * Side), N.z);
// The sheet is seen from both sides
WorldNormal -= 2.0 * min(dot(WorldNormal, Eyeward), 0.0) * Eyeward;
float3 Snow = float3(0.80, 0.85, 0.88) * lerp(0.55, 1.0, saturate(Fine.g * 0.9 + Tiny.a * 1.1 - 0.25));
return lerp(Deep * (1.0 + 1.5 * Edge), Snow, White);
