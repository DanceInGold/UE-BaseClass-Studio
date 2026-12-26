// Trees, bushes, grass and rocks. Real leaves instead of cut out pictures, so Nanite draws them without overdraw.
// In: Uv, Info (kind, weight), Part (random, shade), Tree (random number of the instance), VertexNormal, Depth, Facing, Wetness, Snow, Autumn
// Out: base color, Rough, Through (light through the leaf), WorldNormal, Shade
int Kind = (int)round(Info.x);
float R = Part.x, S = Part.y;
float3 N = normalize(VertexNormal);
float Vary = frac(Tree * 5.31 + R * 0.45);
float3 Color = float3(0.05, 0.08, 0.02);
float3 Light = float3(0, 0, 0);
float Gloss = 0.62;
if (Kind == 0)
{
	float Ridge = Lw.Noise(Uv * float2(26.0, 5.0)) * 0.7 + Lw.Noise(Uv * float2(60.0, 14.0)) * 0.3;
	Color = lerp(float3(0.075, 0.055, 0.040), float3(0.20, 0.165, 0.13), Ridge);
	// Birch: white with dark bands
	if (R > 0.02 && R < 0.12) Color = lerp(float3(0.62, 0.60, 0.56), float3(0.05, 0.045, 0.04), Lw.Soft(0.62, 0.72, Lw.Noise(Uv * float2(5.0, 22.0))));
	Gloss = 0.9;
}
else if (Kind == 8)
{
	float Rough1 = Lw.Fbm(Uv * 2.6 + Tree * 11.0);
	Color = lerp(float3(0.16, 0.15, 0.135), float3(0.38, 0.36, 0.32), Rough1);
	Color = lerp(Color, float3(0.10, 0.13, 0.045), Lw.Soft(0.5, 0.75, N.z * 0.6 + Rough1 * 0.45) * 0.7);
	Gloss = 0.88;
}
else if (Kind == 6) { Color = lerp(float3(0.16, 0.24, 0.06), float3(0.34, 0.33, 0.12), R); Gloss = 0.4; }
else if (Kind == 7) { Color = lerp(float3(0.20, 0.12, 0.05), float3(0.32, 0.22, 0.09), R); }
else
{
	if (Kind == 1) { Color = lerp(float3(0.045, 0.085, 0.018), float3(0.105, 0.145, 0.032), Vary); Light = float3(0.20, 0.30, 0.035); }
	else if (Kind == 2) { Color = lerp(float3(0.022, 0.050, 0.022), float3(0.050, 0.082, 0.030), Vary); Light = float3(0.05, 0.085, 0.018); }
	else if (Kind == 3) { Color = lerp(float3(0.055, 0.10, 0.022), float3(0.13, 0.16, 0.04), Vary); Light = float3(0.16, 0.23, 0.035); Gloss = 0.42; }
	else if (Kind == 4) { Color = lerp(float3(0.075, 0.12, 0.026), float3(0.21, 0.20, 0.07), frac(R + Tree * 0.6)); Light = float3(0.20, 0.26, 0.05); }
	else { Color = lerp(float3(0.70, 0.46, 0.03), float3(0.60, 0.10, 0.08), step(0.6, Tree)); Light = Color * 0.5; }
	if (Kind == 1 || Kind == 4)
	{
		// Every tree turns on its own day, some to yellow, some to red
		float Turn = Kind == 4 ? Autumn * 0.6 : saturate(Autumn * 1.6 - Tree * 0.6 + (R - 0.5) * 0.3);
		float3 Fall = Kind == 4 ? float3(0.30, 0.24, 0.10) : lerp(lerp(float3(0.42, 0.26, 0.03), float3(0.40, 0.11, 0.015), Tree), float3(0.20, 0.09, 0.03), R * 0.5);
		Color = lerp(Color, Fall, Turn);
		Light = lerp(Light, Fall * 0.9, Turn);
	}
	// Leaf veins and lighter tips close by
	float Near = 1.0 - Lw.Pick(300.0, 1500.0, Depth);
	Color *= lerp(1.0, 0.82 + 0.36 * Lw.Soft(0.02, 0.10, abs(Uv.x - 0.5)), Near);
	Color *= lerp(0.9, 1.12, Uv.y);
}
bool bGreen = Kind >= 1 && Kind <= 5;
Color *= lerp(0.42, 1.0, S);
Light *= lerp(0.35, 1.0, S);
float Wet = Wetness * (bGreen ? 0.7 : 1.0) * lerp(0.4, 1.0, S);
Color *= lerp(1.0, 0.72, Wet);
Gloss = lerp(Gloss, 0.24, Wet * 0.75);
float Cover = Snow * Lw.Soft(0.15, 0.62, N.z + (R - 0.5) * 0.4) * Lw.Soft(0.5, 0.95, S);
Color = lerp(Color, float3(0.80, 0.83, 0.88), Cover);
Light *= 1.0 - Cover * 0.8;
// The crown is lit like a ball, the far side of a leaf must not turn dark because of its back
WorldNormal = bGreen ? N : N * (Facing < 0.0 ? -1.0 : 1.0);
Rough = Gloss;
Through = bGreen ? Light : float3(0, 0, 0);
Shade = lerp(0.35, 1.0, S);
return saturate(Color);
