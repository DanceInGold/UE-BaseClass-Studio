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
		float Up = (saturate((Height - Span.z) * Span.w) * 31.0 + 0.5) / 32.0;
		float2 Wide = Texture2DSampleLevel(Shape, ShapeSampler, float2((saturate((X - Span.x) * Span.y) * 127.0 + 0.5) / 129.0, Up), 0).rg;
		return (Side > 0.0 ? Wide.x : Wide.y) * 100.0;
	}
	// How far the side of the hull is out at this height above the calm sea, also when the ship leans to one side or to the front. Lean: HullLean in bow_wpo.hlsl
	float Skin(Texture2D Shape, SamplerState ShapeSampler, float X, float Z, float Side, float4 Lean, float4 Span)
	{
		float Up = Z - Lean.x;
		float First = Half(Shape, ShapeSampler, X, Up - X * Lean.y, Side, Span);
		return Half(Shape, ShapeSampler, X, Up - X * Lean.y - Side * First * Lean.z, Side, Span) - Side * Up * Lean.z;
	}
	// Where the hull ends at the front at this height
	float Stem(Texture2D Shape, SamplerState ShapeSampler, float Height, float4 Span)
	{
		float Up = (saturate((Height - Span.z) * Span.w) * 31.0 + 0.5) / 32.0;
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
	// Tall: as in Section. Water thrown far out keeps the size of its foam, or it would be drawn out into large smooth patches
	float2 Pattern(float Back, float Across, float2 Tall, float4 Size, float4 Flow)
	{
		return float2(Back - Flow.x, (Across * 1.6 * lerp(1.0, max(Tall.y, 1.0), 0.7) + 0.35 * Back / Size.y) * Tall.x) * Flow.y;
	}
	// Out: cm beside the hull at the water, cm above the water. Across: 0 at the hull, 1 at the foot. Tall: height of the crest on this side in cm and how
	// far it goes outward, 1 without an impact. Flare: how much wider the hull is at the crest than at the water, in cm. There the water leaves it
	float2 Section(float Back, float Across, float2 Tall, float Flare, float4 Size)
	{
		float Way = Back / Size.y;
		float Z = Tall.x * Rise(Back, Size);
		// Thrown hard it bounces off the hull and flies in an arc: hardly higher, but outward. Along the ship it stays a wide belt while it gets lower
		float Throw = saturate(Tall.y - 1.0);
		float Belt = Tall.x * 0.85 * Lw.Soft(0.3, 1.0, Way) * (1.0 - Lw.Soft(0.5, 1.0, Back / Size.z));
		float Reach = max(Z, Belt * Throw) * Tall.y;
		// The ridge leaves the hull behind the crest, between both lies dark water
		float Away = Flare * Throw + (Tall.x * 0.30 * Lw.Soft(0.55, 1.7, Way) + max(Back - Size.y, 0.0) * 0.11) * Tall.y;
		float Held = 1.0 - Lw.Soft(0.9, 1.7, Way);
		float Tip = Size.w * Lw.Soft(0.35, 1.0, Way) * (1.0 - 0.65 * Lw.Soft(1.3, 2.6, Way));
		float2 At[8] = {
			float2(0.0, lerp(lerp(-30.0, 0.55 * Z, Throw), Z * 0.96, Held)), float2(0.0, lerp(lerp(-30.0, 0.55 * Z, Throw), Z * 0.96, Held)), float2(lerp(Away * 0.55, Flare, Held * Throw), lerp(Z * lerp(0.45, 0.8, Throw), lerp(Z, 0.93 * Z, Throw), Held)), float2(Away + lerp(0.06, 0.14, Throw) * Reach, Z),
			float2(Away + lerp(0.24 + 0.34 * Tip, 0.52, Throw) * Reach, lerp(0.80 - 0.10 * Tip, 0.92, Throw) * Z), float2(Away + lerp(0.40 - 0.06 * Tip, 0.86, Throw) * Reach, lerp(0.38, 0.52, Throw) * Z), float2(Away + lerp(0.95, 1.10, Throw) * Reach + 25.0, -45.0), float2(Away + 1.4 * Reach + 50.0, -90.0) };
		float Q = saturate(Across) * 4.9999;
		int I = (int)floor(Q);
		float T = Q - floor(Q);
		float2 A = At[I], B = At[I + 1], C = At[I + 2], D = At[I + 3];
		return 0.5 * (2.0 * B + (C - A) * T + (2.0 * A - 5.0 * B + 4.0 * C - D) * T * T + (3.0 * B - A - 3.0 * C + D) * T * T * T);
	}
	// The same with the lumps of broken water. Only lumps the strip has enough places for, smaller ones would jump from corner to corner while they pass
	float2 Surface(Texture2D Foam, SamplerState FoamSampler, float Back, float Across, float Side, float2 Tall, float Flare, float4 Size, float4 Flow)
	{
		float2 Cut = Section(Back, Across, Tall, Flare, Size);
		float2 Q = Pattern(Back, Across, Tall, Size, Flow);
		float Level = log2(max(Size.z / 160.0 * 1.5 * Flow.y * 512.0, 1.0)) + 0.7;
		float Lump = Texture2DSampleLevel(Foam, FoamSampler, Q * float2(1.0, 0.7) + Side * 0.23, Level).a * 0.7 + Texture2DSampleLevel(Foam, FoamSampler, Q * float2(2.7, 1.9) + 0.41, Level + 1.4).a * 0.3 - 0.5;
		return Cut + float2(0.5, 0.6) * Lump * max(Cut.y, 0.0) * Lw.Soft(0.5, 1.5, Back / Size.y) * Lw.Soft(0.0, 0.3, Across);
	}
};
FBow Bow;
Bow.Lw = Lw;
