// Shape of the hull at the water, measured by LivingHull.cpp and put together by HullPixels in LivingMath.h: 128 places along the ship, 16 heights.
// Red and green: half width to the right and to the left in m. Blue and alpha: how much the side leans. One more place per height knows the ends of the
// ship in m, red the stern and green the bow.
struct FHull
{
	// How far a place is away from the hull in cm, negative inside. L: cm in front of the ship and to its right, Height: cm above the ship,
	// Span: where the picture starts along the ship in cm, 1/length, lowest height in cm, 1/height
	float Outside(Texture2D Shape, SamplerState ShapeSampler, float2 L, float Height, float4 Span)
	{
		if (Span.y <= 0.0) return 100000.0;
		float Up = (saturate((Height - Span.z) * Span.w) * 15.0 + 0.5) / 16.0;
		float4 Side = Texture2DSampleLevel(Shape, ShapeSampler, float2((saturate((L.x - Span.x) * Span.y) * 127.0 + 0.5) / 129.0, Up), 0);
		float2 Ends = Texture2DSampleLevel(Shape, ShapeSampler, float2(128.5 / 129.0, Up), 0).rg * 100.0;
		float2 Away = float2(max((L.y - Side.x * 100.0) * Side.z, (-L.y - Side.y * 100.0) * Side.w), max(Ends.x - L.x, L.x - Ends.y));
		return length(max(Away, 0.0)) + min(max(Away.x, Away.y), 0.0);
	}
	// Cm in front of the ship and to its right. Way: its place and direction
	float2 Local(float2 Place, float4 Way)
	{
		float2 Off = Place - Way.xy;
		return float2(dot(Off, Way.zw), dot(Off, float2(-Way.w, Way.z)));
	}
};
FHull Body;
