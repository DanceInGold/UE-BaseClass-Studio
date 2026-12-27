// Shape of the sheet of water a bow throws up: it climbs the hull behind the stem, tips over at its crest and runs on as a ridge of foam that leaves
// the hull. The height and the place of the crest come from BowWave in LivingBow.h, the hull is the measured one, see hull.hlsl.
// Size: height of the crest, its way behind the stem, length of the sheet (all in cm), how far it tips over (0 to 1)
struct FBow
{
	// A struct inside of a function does not see the variables around it, so it carries the helpers along
	FLw Lw;
	// Half width of the hull in cm. X: cm in front of the ship, Height: cm above the ship, Side: 1 right, -1 left
	float Half(Texture2D Shape, SamplerState ShapeSampler, float X, float Height, float Side, float4 Span)
	{
		float Up = (saturate((Height - Span.z) * Span.w) * 15.0 + 0.5) / 16.0;
		float2 Wide = Texture2DSampleLevel(Shape, ShapeSampler, float2((saturate((X - Span.x) * Span.y) * 127.0 + 0.5) / 129.0, Up), 0).rg;
		return (Side > 0.0 ? Wide.x : Wide.y) * 100.0;
	}
	// Where the hull ends at the front at this height
	float Stem(Texture2D Shape, SamplerState ShapeSampler, float Height, float4 Span)
	{
		float Up = (saturate((Height - Span.z) * Span.w) * 15.0 + 0.5) / 16.0;
		return Texture2DSampleLevel(Shape, ShapeSampler, float2(128.5 / 129.0, Up), 0).g * 100.0;
	}
	// Height of the ridge at a way behind the stem, as a share of the crest
	float Rise(float Back, float4 Size)
	{
		float Up = 1.0 - saturate(Back / Size.y);
		float Down = saturate((Back - Size.y) / max(Size.z - Size.y, 1.0));
		return lerp(0.10, 1.0, 1.0 - Up * Up) * lerp(1.0, 0.42, Lw.Soft(0.0, 0.38, Down)) * (1.0 - Lw.Soft(0.35, 1.0, Down));
	}
	// The pattern of the foam. The water stands still in the world while the ship runs through it, so it runs along the hull, and it climbs the sheet
	float2 Pattern(float Back, float Across, float Tall, float4 Size, float4 Flow)
	{
		return float2(Back - Flow.x, (Across * 1.6 + 0.35 * Back / Size.y) * Tall) * Flow.y;
	}
	// Out: cm beside the hull at the water, cm above the water. Across: 0 at the hull, 1 at the foot. Tall: height of the crest on this side in cm
	float2 Section(float Back, float Across, float Tall, float4 Size)
	{
		float Way = Back / Size.y;
		float Z = Tall * Rise(Back, Size);
		// The ridge leaves the hull behind the crest, between both lies dark water
		float Away = Tall * 0.30 * Lw.Soft(0.55, 1.7, Way) + max(Back - Size.y, 0.0) * 0.11;
		float Held = 1.0 - Lw.Soft(0.9, 1.7, Way);
		float Tip = Size.w * Lw.Soft(0.35, 1.0, Way) * (1.0 - 0.65 * Lw.Soft(1.3, 2.6, Way));
		float2 At[8] = {
			float2(0.0, lerp(-30.0, Z * 0.96, Held)), float2(0.0, lerp(-30.0, Z * 0.96, Held)), float2(Away * 0.55, lerp(Z * 0.45, Z, Held)), float2(Away + 0.06 * Z, Z),
			float2(Away + (0.24 + 0.34 * Tip) * Z, (0.80 - 0.10 * Tip) * Z), float2(Away + (0.40 - 0.06 * Tip) * Z, 0.38 * Z), float2(Away + 0.95 * Z + 25.0, -45.0), float2(Away + 1.4 * Z + 50.0, -90.0) };
		float Q = saturate(Across) * 4.9999;
		int I = (int)floor(Q);
		float T = Q - floor(Q);
		float2 A = At[I], B = At[I + 1], C = At[I + 2], D = At[I + 3];
		return 0.5 * (2.0 * B + (C - A) * T + (2.0 * A - 5.0 * B + 4.0 * C - D) * T * T + (3.0 * B - A - 3.0 * C + D) * T * T * T);
	}
	// The same with the lumps of broken water. Only lumps the strip has enough places for, smaller ones would jump from corner to corner while they pass
	float2 Surface(Texture2D Foam, SamplerState FoamSampler, float Back, float Across, float Side, float Tall, float4 Size, float4 Flow)
	{
		float2 Cut = Section(Back, Across, Tall, Size);
		float2 Q = Pattern(Back, Across, Tall, Size, Flow);
		float Level = log2(max(Size.z / 160.0 * 1.5 * Flow.y * 512.0, 1.0)) + 0.7;
		float Lump = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(1.0, 0.7) + Side * 0.23, Level).a * 0.7 + Texture2DSampleLevel(Foam, FoamSampler, Q * float2(2.7, 1.9) + 0.41, Level + 1.4).a * 0.3 - 0.5;
		return Cut + float2(0.7, 1.0) * Lump * max(Cut.y, 0.0) * Lw.Soft(0.5, 1.5, Back / Size.y) * Lw.Soft(0.0, 0.3, Across);
	}
};
FBow Bow;
Bow.Lw = Lw;
