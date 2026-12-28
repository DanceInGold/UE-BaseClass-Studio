// Houses, harbour and boats. Everything is calculated from the kind of the surface, no texture is needed. Own ones go in front, see surface.hlsl.
// In: Uv, Info (kind, weight), Part (random, shade), Data (house, light, region + wear), VertexNormal, Depth (cm), Wetness, Snow, Night, Awake, SunLight
// Out: base color, Rough, Metal, Glow, WorldNormal, Shade
struct FWall
{
	FLw Lw;
	int Kind;
	// x height in cm, y groove 0 to 1, z random number of the brick, board or tile
	float3 Relief(float2 P)
	{
		float2 Size = float2(1, 1);
		float Shift = 0.0, Gap = 0.008;
		if (Kind == 1) { Size = float2(0.24, 0.075); Shift = 0.5; Gap = 0.006; }
		else if (Kind == 2 || Kind == 20) { Size = float2(0.62, 0.31); Shift = 0.37; Gap = 0.012; }
		else if (Kind == 3) { Size = float2(3.7, 0.17); Shift = 0.31; Gap = 0.007; }
		else if (Kind == 8) { Size = float2(0.26, 0.21); Shift = 0.5; Gap = 0.005; }
		else if (Kind == 7) { Size = float2(0.23, 0.34); }
		else if (Kind == 13) { Size = float2(0.27, 0.36); }
		else if (Kind == 18) { Size = float2(8.0, 0.055); }
		else if (Kind == 9) { Size = float2(0.45, 40.0); }
		else if (Kind == 17) { Size = float2(0.28, 40.0); }
		else if (Kind == 25) { Size = float2(4.0, 0.22); Shift = 0.4; Gap = 0.004; }
		else if (Kind == 10) { Size = float2(2.4, 1.2); Gap = 0.006; }
		else { return float3(Lw.Noise(P * 9.0) * 0.12, 0, 0.5); }
		float2 Q = P / Size;
		float Row = floor(Q.y);
		Q.x += Row * Shift;
		float2 Cell = floor(Q);
		float2 F = frac(Q);
		float R = Lw.Hash(Cell + 17.0);
		float2 Edge = min(F, 1.0 - F) * Size;
		float Groove = 1.0 - Lw.Soft(0.0, Gap, min(Edge.x, Edge.y));
		if (Kind == 7) { float A = abs(F.x - 0.5) * 2.0; return float3((1.0 - A * A) * 4.0 + (1.0 - F.y) * -1.6, Lw.Soft(0.86, 1.0, F.y) * 0.8 + Lw.Soft(0.85, 1.0, A) * 0.6, R); }
		if (Kind == 13) { float A = abs(F.x - 0.5) * 2.0; float Pipe = A < 0.42 ? sqrt(max(0.0, 1.0 - A * A / 0.18)) * 6.5 : A * 0.6; return float3(Pipe - F.y * 0.6, Lw.Soft(0.94, 1.0, F.y) * 0.5 + (A > 0.42 ? 0.45 : 0.0), R); }
		if (Kind == 8) return float3(F.y * 1.4 - Groove * 1.0, Groove, R);
		if (Kind == 3 || Kind == 18) return float3((1.0 - F.y) * (Kind == 18 ? 2.2 : 1.7), Kind == 18 ? Lw.Soft(0.7, 1.0, F.y) * 0.7 : Groove, R);
		if (Kind == 9) return float3(Lw.Soft(0.1, 0.0, min(F.x, 1.0 - F.x)) * 3.0, 0.0, R);
		if (Kind == 17) return float3(Lw.Soft(0.18, 0.32, abs(F.x - 0.5)) * 3.6, 0.0, R);
		if (Kind == 2 || Kind == 20) return float3((1.0 - Groove) * (1.0 + R * 1.2) + Lw.Noise(P * 14.0) * 0.5, Groove, R);
		return float3(-Groove * (Kind == 1 ? 0.8 : 0.4), Groove, R);
	}
};
FWall Wall;
Wall.Lw = Lw;
int Kind = (int)round(Info.x);
// Walls that are brick on one house and render on the next, near and far away the same
if (Kind == 26) Kind = Lw.Hash(float2(round(Data.x * 255.0) + 11.0, 2.0)) < 0.4 ? 0 : 1;
Wall.Kind = Kind;
// Before the comma the region: 0 is none, for boats and everything else that moves
float House = Data.x, Light = Data.y, Region = floor(Data.z), Wear = frac(Data.z);
float3 N = normalize(VertexNormal);
float3 Along = abs(N.z) > 0.97 ? float3(1, 0, 0) : normalize(cross(float3(0, 0, 1), N));
float3 Upward = cross(N, Along);
float Near = 1.0 - Lw.Pick(2500.0, 14000.0, Depth);
float3 Here = Wall.Relief(Uv);
float3 Bump = float3(0, 0, 0);
if (Near > 0.0)
{
	const float Step = 0.004;
	float Dx = (Wall.Relief(Uv + float2(Step, 0)).x - Here.x) / (Step * 100.0);
	float Dy = (Wall.Relief(Uv + float2(0, Step)).x - Here.x) / (Step * 100.0);
	Bump = -(Along * clamp(Dx, -2.5, 2.5) + Upward * clamp(Dy, -2.5, 2.5)) * Near;
}
float Large = Lw.Fbm(Uv * 0.7 + House * 31.0);
float Fine = Lw.Fbm(Uv * 9.0 + House * 7.0);

// Colors of the walls: lime wash and render, then painted boards
float3 Render = House < 0.22 ? float3(0.80, 0.77, 0.70) : House < 0.42 ? float3(0.76, 0.66, 0.48) : House < 0.56 ? float3(0.70, 0.49, 0.27) : House < 0.68 ? float3(0.66, 0.39, 0.29) : House < 0.84 ? float3(0.82, 0.80, 0.76) : float3(0.70, 0.62, 0.50);
float3 Paint = House < 0.30 ? float3(0.30, 0.055, 0.035) : House < 0.44 ? float3(0.62, 0.40, 0.13) : House < 0.66 ? float3(0.74, 0.73, 0.69) : House < 0.78 ? float3(0.16, 0.25, 0.30) : House < 0.90 ? float3(0.13, 0.20, 0.14) : float3(0.50, 0.55, 0.55);
float3 Accent = House < 0.2 ? float3(0.05, 0.13, 0.10) : House < 0.4 ? float3(0.05, 0.10, 0.18) : House < 0.6 ? float3(0.22, 0.05, 0.04) : House < 0.8 ? float3(0.18, 0.10, 0.05) : float3(0.09, 0.17, 0.20);
float3 Color = Render;
float R = 0.85, M = 0.0;
float3 Emit = float3(0, 0, 0);
float3 Warm = lerp(float3(1.0, 0.50, 0.17), float3(1.0, 0.74, 0.42), frac(Light * 7.3));
if (frac(Light * 23.7) > 0.93) Warm = float3(0.45, 0.62, 1.0);

if (Kind == 0) { Color = Render * lerp(0.86, 1.05, Fine); }
else if (Kind == 1) { float3 Clay = lerp(float3(0.30, 0.095, 0.055), float3(0.46, 0.19, 0.11), Here.z); Clay *= House > 0.8 ? float3(1.3, 1.5, 1.5) : float3(1, 1, 1); Color = lerp(Clay * (0.75 + 0.4 * Fine), float3(0.50, 0.47, 0.42), Here.y); }
else if (Kind == 2 || Kind == 20) { Color = lerp(float3(0.36, 0.33, 0.28), float3(0.52, 0.48, 0.41), Here.z) * (0.72 + 0.5 * Fine) * (1.0 - 0.45 * Here.y); if (Kind == 20) Color *= 0.72; }
else if (Kind == 3) { Color = Paint * (0.86 + 0.24 * Here.z) * (1.0 - 0.55 * Here.y) * (0.92 + 0.12 * Lw.Noise(Uv * float2(2.0, 40.0))); R = 0.7; }
else if (Kind == 4) { Color = float3(0.085, 0.052, 0.033) * (0.7 + 0.7 * Lw.Noise(Uv * float2(3.0, 30.0))); R = 0.75; }
else if (Kind == 6) { Color = float3(0.66, 0.64, 0.59); R = 0.6; }
else if (Kind == 22) { Color = float3(0.80, 0.80, 0.78); R = 0.5; }
else if (Kind == 7) { Color = lerp(float3(0.38, 0.12, 0.055), float3(0.58, 0.25, 0.13), Here.z) * (0.7 + 0.5 * Fine); }
else if (Kind == 8) { Color = lerp(float3(0.055, 0.062, 0.072), float3(0.14, 0.15, 0.165), Here.z); R = 0.5; }
else if (Kind == 13) { Color = lerp(House > 0.72 ? float3(0.03, 0.12, 0.11) : float3(0.085, 0.09, 0.10), float3(0.16, 0.17, 0.18), Here.z * 0.5); R = 0.28; }
else if (Kind == 9) { Color = House < 0.4 ? float3(0.42, 0.43, 0.44) : House < 0.7 ? float3(0.28, 0.08, 0.05) : float3(0.12, 0.22, 0.20); R = 0.42; M = House < 0.4 ? 0.8 : 0.0; }
else if (Kind == 10) { Color = lerp(float3(0.40, 0.39, 0.37), float3(0.50, 0.49, 0.46), Large) * (0.85 + 0.25 * Fine); }
else if (Kind == 11) { Color = float3(0.23, 0.22, 0.21) * (0.7 + 0.6 * Fine); R = 0.95; }
else if (Kind == 12) { float2 Panel = abs(frac(Uv * float2(2.0, 3.0)) - 0.5); Color = Accent * (1.15 - 0.5 * Lw.Soft(0.36, 0.42, max(Panel.x, Panel.y))); R = 0.45; }
else if (Kind == 18) { Color = Accent * 1.6; R = 0.6; }
else if (Kind == 19) { float Stripe = step(0.5, frac(Uv.x * 4.0)); Color = lerp(float3(0.78, 0.75, 0.68), lerp(float3(0.55, 0.05, 0.04), float3(0.04, 0.16, 0.22), step(0.5, House)), Stripe); R = 0.9; }
else if (Kind == 16) { Color = lerp(float3(0.55, 0.36, 0.03), float3(0.05, 0.13, 0.30), step(0.45, House)); R = 0.5; }
else if (Kind == 17) { float C = frac(Part.x * 7.0 + Light * 5.0); Color = C < 0.2 ? float3(0.42, 0.06, 0.04) : C < 0.4 ? float3(0.03, 0.13, 0.30) : C < 0.55 ? float3(0.50, 0.24, 0.03) : C < 0.7 ? float3(0.03, 0.22, 0.14) : C < 0.85 ? float3(0.42, 0.43, 0.43) : float3(0.10, 0.10, 0.12); Color *= 0.85 + 0.3 * Fine; R = 0.55; }
else if (Kind == 23) { Color = frac(Uv.y / 7.0) < 0.5 ? float3(0.55, 0.035, 0.03) : float3(0.80, 0.79, 0.76); R = 0.45; }
else if (Kind == 24) { Color = House < 0.5 ? float3(0.16, 0.38, 0.30) : float3(0.75, 0.52, 0.16); R = House < 0.5 ? 0.6 : 0.3; M = House < 0.5 ? 0.0 : 0.9; }
else if (Kind == 25) { Color = House < 0.25 ? float3(0.72, 0.72, 0.70) : House < 0.5 ? float3(0.03, 0.12, 0.28) : House < 0.7 ? float3(0.38, 0.05, 0.035) : House < 0.85 ? float3(0.03, 0.20, 0.15) : float3(0.20, 0.10, 0.05); R = 0.4; }
else if (Kind == 5)
{
	// A pane with a room behind it: curtains at the sides, in the evening somebody is at home
	float On = step(Light, Awake) * Night;
	float Curtain = Lw.Soft(0.30, 0.42, abs(Uv.x - 0.5 + 0.08 * sin(Uv.y * 40.0 + House * 9.0) * 0.1)) * step(0.4, frac(Light * 5.1));
	Color = lerp(float3(0.018, 0.024, 0.030), float3(0.22, 0.20, 0.17), Curtain * 0.6);
	R = 0.07;
	Emit = Warm * On * lerp(0.55 + 0.6 * Lw.Soft(1.1, 0.1, length(Uv - float2(0.5, 0.75))), 0.4, Curtain);
}
else if (Kind == 14) { Color = float3(0.74, 0.69, 0.58); R = 0.9; Emit = float3(1.0, 0.62, 0.28) * step(Light, Awake + 0.12) * Night * 0.75; }
else if (Kind == 15)
{
	float2 Pane = Uv / float2(1.5, 3.4);
	float2 E = min(frac(Pane), 1.0 - frac(Pane)) * float2(1.5, 3.4);
	// Far away a pane is smaller than a pixel. The mean of frame and lit rooms does not flicker
	float Far = saturate((Depth - 40000.0) / 80000.0), Blur = saturate((Depth - 150000.0) / 250000.0);
	float Frame = lerp(1.0 - Lw.Soft(0.03, 0.05, min(E.x, E.y)), 0.07, Far);
	float Lit = Lw.Hash(floor(Pane * float2(0.34, 1.0)) + floor(Light * 91.0));
	float Rooms = Awake * 0.55;
	float Cold = lerp(step(0.6, Lw.Hash(floor(Pane * float2(0.34, 1.0)) + 3.0)), 0.4, Blur);
	Color = lerp(lerp(float3(0.025, 0.05, 0.065), float3(0.05, 0.055, 0.05), House), float3(0.32, 0.33, 0.34), Frame);
	R = lerp(0.06, 0.4, Frame);
	// The whole wall is glass here, so it gives less light than a window
	Emit = lerp(float3(1.0, 0.72, 0.42), float3(0.85, 0.92, 1.0), Cold) * lerp(step(Lit, Rooms), Rooms * (0.08 + 0.35 * step(0.45, Lw.Hash(float2(floor(Pane.y / 2.0), floor(Light * 91.0))))), Blur) * Night * (1.0 - Frame) * 0.16;
}
else if (Kind == 21) { Color = float3(0.8, 0.6, 0.4); Emit = float3(1.0, 0.55, 0.22) * Night * 5.0; }

//SURFACE
bool bClean = Kind == 5 || Kind == 14 || Kind == 15 || Kind == 21;
if (!bClean)
{
	// Rain leaves streaks, corners stay dark, the foot of a wall gets green
	float Streak = Lw.Noise(float2(Uv.x * 7.0, Uv.y * 0.35 + House * 5.0));
	float Dirt = saturate(Wear * (0.25 + 1.1 * Lw.Soft(0.45, 0.9, Streak * 0.6 + Large * 0.5)));
	Color = lerp(Color, Color * float3(0.52, 0.48, 0.40), Dirt * 0.75);
	Color *= lerp(0.88, 1.06, Large);
}
Color *= lerp(0.45, 1.0, Part.y);
// Wet surfaces are darker and shine
float Open = Lw.Pick(-0.2, 0.35, N.z + 0.25) * Part.y;
float Wet = Wetness * lerp(0.45, 1.0, saturate(N.z)) * Part.y;
if (!bClean) { Color *= lerp(1.0, 0.62, Wet); R = lerp(R, 0.18, Wet * 0.8); }
// Snow lies on everything flat enough
float Cover = Snow * Lw.Soft(0.35, 0.72, N.z + (Fine - 0.5) * 0.25) * Lw.Soft(0.35, 0.7, Part.y);
if (Kind == 21 || Kind == 5) Cover = 0.0;
Color = lerp(Color, float3(0.80, 0.83, 0.88), Cover);
R = lerp(R, 0.75, Cover);
M *= 1.0 - Cover;
Rough = R;
Metal = M;
Glow = Emit * SunLight * 0.02;
WorldNormal = normalize(N + Bump * (1.0 - Cover * 0.8));
Shade = lerp(0.55, 1.0, Part.y) * (1.0 - Here.y * 0.5 * Near);
return saturate(Color);
