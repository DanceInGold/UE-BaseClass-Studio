// In: Uv (v from belly -1 to back 1), Info (kind), Sea, Data, VertexNormal, Wetness. Out: base color, Rough
int Kind = (int)round(Info.x);
float3 Color;
Rough = 0.8;
if (Sea < 0.5)
{
	Color = Kind == 0 ? float3(0.42, 0.45, 0.48) : Kind == 1 ? float3(0.86, 0.86, 0.84) : Kind == 2 ? float3(0.035, 0.035, 0.04) : Kind == 3 ? float3(0.75, 0.42, 0.04) : float3(0.01, 0.01, 0.01);
	if (Kind < 3) Color *= 0.9 + 0.2 * Lw.Noise(Uv * float2(14.0, 9.0));
}
else
{
	// Dark back, light belly, a soft line in between
	float Back = Lw.Soft(-0.45, 0.10, Uv.y + 0.18 * sin(Info.y * 7.0) + 0.08 * Lw.Noise(Uv * 6.0));
	Color = lerp(float3(0.52, 0.54, 0.55), float3(0.075, 0.095, 0.115), Kind == 1 || Kind == 0 ? Back : 1.0);
	if (Kind == 4) Color = float3(0.01, 0.01, 0.01);
	Color *= 0.92 + 0.16 * Lw.Noise(Uv * float2(9.0, 21.0) + Info.y * 13.0);
	Rough = 0.16;
}
return Color;
