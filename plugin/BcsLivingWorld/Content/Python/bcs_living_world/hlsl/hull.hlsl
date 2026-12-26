// Shape of the hull at the water, measured by LivingHull.cpp: 128 places along the ship, 16 heights.
// Red and green: half width to the right and to the left in m, outside of the hull the way back to it as a negative number. Blue and alpha: how much the side leans.
struct FHull
{
	// How far a place is away from the side of the hull in cm, negative inside. L: cm in front of the ship and to its right, Height: cm above the ship,
	// Span: where the picture starts along the ship in cm, 1/length, lowest height in cm, 1/height
	float Outside(Texture2D Shape, SamplerState ShapeSampler, float2 L, float Height, float4 Span)
	{
		if (Span.y <= 0.0) return 100000.0;
		float Along = (L.x - Span.x) * Span.y;
		float2 Uv = (saturate(float2(Along, (Height - Span.z) * Span.w)) * float2(127.0, 15.0) + 0.5) / float2(128.0, 16.0);
		float4 Side = Texture2DSampleLevel(Shape, ShapeSampler, Uv, 0);
		return max((L.y - Side.x * 100.0) * Side.z, (-L.y - Side.y * 100.0) * Side.w) + max(abs(Along - 0.5) - 0.5, 0.0) / Span.y;
	}
	// Cm in front of the ship and to its right. Way: its place and direction
	float2 Local(float2 Place, float4 Way)
	{
		float2 Off = Place - Way.xy;
		return float2(dot(Off, Way.zw), dot(Off, float2(-Way.w, Way.z)));
	}
};
FHull Body;
