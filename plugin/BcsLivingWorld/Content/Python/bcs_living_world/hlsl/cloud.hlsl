// Density of the clouds. In: P (cm from Origin), High (0 bottom, 1 top of the layer), ShapePlace, DetailPlace, MapPlace, State (clouds, kind, rain, thunder), Flash, Air (mean light of the sky), Shape, Detail (volumes), Map
// Out: extinction (1/m), White (albedo), Glow, Dark
float4 M = Texture2DSampleLevel(Map, MapSampler, P.xy * MapPlace.w + MapPlace.xy, 0);
float Many = State.x, Kind = State.y, Heavy = State.z;
Glow = float3(0, 0, 0);
White = 0.98;
Dark = 1.0;
if (Many < 0.01 || High <= 0.0 || High >= 1.0) return 0.0;
// Where are clouds at all, and which: flat sheets, heaps or towers
float Here = saturate(M.r + (M.a - 0.5) * 0.35);
// Limit chosen so that the share of the covered sky is about the number of the weather
float Edge = lerp(0.96, 0.36, Many);
float Cover = Lw.Soft(Edge - 0.15, Edge + 0.15, Here);
Cover = max(Cover, Lw.Soft(0.74, 1.0, Many) * lerp(0.62, 0.95, M.r));
if (Cover < 0.01) return 0.0;
float Local = saturate(Kind + (M.g - 0.5) * 0.55 * (1.0 - abs(Kind - 0.5)));
float Top = lerp(0.20, 1.0, Local * lerp(0.55, 1.0, Cover));
float Foot = 0.02 + 0.05 * M.a;
float Profile = saturate((High - Foot) / lerp(0.10, 0.06, Local)) * saturate((Top - High) / max(Top * lerp(0.65, 0.42, Local), 0.03));
if (Profile < 0.005) return 0.0;
float3 Q = float3(P.xy * ShapePlace.w + ShapePlace.xy, High * lerp(0.35, 0.95, Local) + ShapePlace.z);
float4 S = Texture3DSampleLevel(Shape, ShapeSampler, Q, 0);
float Cells = S.g * 0.625 + S.b * 0.25 + S.a * 0.125;
float Gaps = (1.0 - Cells) * 0.42;
float Body = saturate((S.r - Gaps) / (1.0 - Gaps));
float Need = 1.0 - Cover * lerp(1.0, 0.86, High) * sqrt(Profile);
float Density = saturate((Body - Need) / max(1.0 - Need, 0.02)) * Cover;
// A closed cover has thin and thick places, but no holes
float Closed = Lw.Soft(0.84, 0.95, Many) * sqrt(Profile) * lerp(0.24, 0.60, S.r);
if (max(Density, Closed) < 0.002) return 0.0;
// Frayed at the bottom, cauliflower at the top
float3 D = Texture3DSampleLevel(Detail, DetailSampler, float3(P.xy * DetailPlace.w + DetailPlace.xy + S.gb * 0.06, High * 6.0 + DetailPlace.z), 0).rgb;
float Fray = D.r * 0.625 + D.g * 0.25 + D.b * 0.125;
Fray = lerp(Fray, 1.0 - Fray, saturate(High * 7.0));
Density = saturate((Density - Fray * 0.34 * (1.0 - Density)) / (1.0 - Fray * 0.34));
Density = max(Density, Closed);
Density *= lerp(0.55, 1.0, saturate(High * 3.0));
White = lerp(0.985, 0.90, Heavy * 0.8 + State.w * 0.2);
Dark = lerp(1.0, saturate(0.25 + High * 1.3), 0.35 + 0.5 * Heavy);
// Thick places of a closed cover are darker from below, that gives a grey sky its shape
float Lump = Lw.Soft(0.42, 0.78, S.r * 0.55 + M.a * 0.3 + S.b * 0.15);
Dark *= lerp(1.0, lerp(1.35 - 0.95 * Lump, 1.5 - 1.38 * Lump, Heavy), Lw.Soft(0.55, 0.95, Many));
if (Flash.w > 0.0)
{
	float Far = length(float3(P.xy, P.z) - Flash.xyz) * 0.00001;
	Glow = float3(0.72, 0.82, 1.0) * Flash.w * exp(-Far * Far / 3.0) * 0.012;
}
float Extinction = pow(Density, 0.85) * lerp(0.032, 0.10, saturate(Heavy + State.w * 0.5));
// The engine lights clouds from all sides with the blue of a clear sky. Below a closed cover the thick places would look like blue holes,
// but there the light has been thrown around in the clouds so often that it is grey
float Gray = Lw.Soft(0.65, 0.95, Many);
Glow += Extinction * White * Dark * Gray * dot(Air, float3(0.3, 0.5, 0.2)) * float3(0.97, 1.0, 1.05) * lerp(1.0, 0.45, Heavy);
Dark *= 1.0 - Gray;
return Extinction;
