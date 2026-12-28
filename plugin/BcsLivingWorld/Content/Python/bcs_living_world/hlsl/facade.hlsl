// Windows on the walls of real houses far away, drawn before building.hlsl looks at the kind of the surface.
// In: Panel (modules along the wall, floors down from the eaves), Place (region out of 255). Info.x is the wall, with 32 more for narrow and 64 more for wide windows
Data.z = clamp(Data.z, 0.01, 0.99) + round(Place * 255.0);
float Front = floor(Info.x / 32.0 + 0.02);
Info.x -= Front * 32.0;
if (Front > 0.5)
{
	float2 Low = Front > 1.5 ? float2(0.11, 0.23) : float2(0.30, 0.26);
	float2 High = Front > 1.5 ? float2(0.89, 0.82) : float2(0.70, 0.79);
	// Measured before anything is cut into pieces
	float2 Pixel = fwidth(Panel);
	float2 Inside = (float2(frac(Panel.x), 1.0 - frac(Panel.y)) - Low) / (High - Low);
	if (Panel.y > 0.0 && Uv.y > 0.3 && max(Pixel.x, Pixel.y) < 0.8 && all(Inside > 0.0) && all(Inside < 1.0))
	{
		float2 Edge = min(Inside, 1.0 - Inside) * (High - Low) * 3.0;
		bool bFrame = min(Edge.x, Edge.y) < 0.06 || abs(Inside.x - 0.5) * (High.x - Low.x) * 3.0 < 0.03;
		Data.y = Lw.Hash(floor(Panel) + floor(Data.y * 211.0));
		Info.x = bFrame ? 6.0 : 5.0;
		Uv = Inside;
	}
}
