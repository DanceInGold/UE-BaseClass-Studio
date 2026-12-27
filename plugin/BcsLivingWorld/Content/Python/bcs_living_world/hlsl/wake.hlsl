// One step of the waves a ship makes, drawn from one picture into the next. The hull pushes the water up at the bow and lets it back along its sides,
// everything else follows from the wave equation: the V behind the ship, its crossing waves and the bend in a curve.
// In: Uv, Before (height cm, speed cm/s, track), Shift (uv to the same place in the picture before, size of a pixel in uv, 1 = start empty),
//     Hull and HullBefore (place in pixels, direction), HullShape and HullSpan (see hull.hlsl), HullLook (size of a pixel in cm, height of the water, stern and bow in cm), Step (s, speed of the waves in pixels/s, height of the push in cm),
//     Bow (what other systems push up at the bow in cm more, left and right, height in cm above which waves break in a curve, how fast as a share per second)
// Out: height, speed, track
float Texel = Shift.z;
float2 At = Uv + Shift.xy;
if (Shift.w > 0.5 || min(At.x, At.y) < Texel || max(At.x, At.y) > 1.0 - Texel) return float3(0, 0, 0);
float3 Here = Texture2DSampleLevel(Before, BeforeSampler, At, 0).rgb;
float3 Near = -4.0 * Here;
float Wide = -4.0 * Here.r;
for (int I = 0; I < 4; ++I)
{
	float2 Way = (I < 2 ? float2(1, 0) : float2(0, 1)) * ((I & 1) ? -Texel : Texel);
	Near += Texture2DSampleLevel(Before, BeforeSampler, At + Way, 0).rgb;
	Wide += Texture2DSampleLevel(Before, BeforeSampler, At + Way * 5.0, 0).r;
}
// Water the hull takes now and took before. It comes back along the whole ship, the stern only leaves a small rest behind. If all of it was missing at the
// edge of the stern at once, the water would drop there like a wall and leave deep furrows
float Taken[2];
float Along = 0.0, Under = 0.0, More = 0.0;
for (int K = 0; K < 2; ++K)
{
	float4 H = K == 0 ? HullBefore : Hull;
	float2 L = Body.Local(Uv / Texel, H) * HullLook.x;
	Along = (L.x - HullLook.z) / (HullLook.w - HullLook.z) * 2.0 - 1.0;
	Under = saturate(0.5 - Body.Outside(HullShape, HullShapeSampler, L, HullLook.y, HullSpan) / (HullLook.x * 2.5));
	Taken[K] = Under * lerp(0.1, 1.0, smoothstep(-1.0, 0.8, Along));
	// Only the front third of the ship
	More = lerp(Bow.x, Bow.y, saturate(0.5 + L.y / (HullLook.x * 4.0))) * smoothstep(0.3, 0.8, Along);
}
// Long waves run faster than short ones, that draws several crests behind each other. The wide sample does that
float Curve = 0.4 * Near.r + 0.6 * Wide / 25.0;
float Beat = saturate(Step.x * 60.0);
float Speed = (Here.g + Step.x * Step.y * Step.y * Curve + 0.02 * Beat * Near.g) * (1.0 - 0.10 * Step.x);
float Height = (Here.r + (Taken[1] - Taken[0]) * Step.z + max(Taken[1] - Taken[0], 0.0) * More) * (1.0 - 0.02 * Step.x) + Step.x * Speed;
// In a curve the hull piles up more water than straight ahead, see BowBreak in LivingMath.h. Straight ahead Bow.w is 0
float Break = saturate(Bow.w * Step.x) * step(Bow.z, Height);
Height = lerp(Height, Bow.z, Break);
Speed = lerp(Speed, min(Speed, 0.0), Break);
// Behind the propellers the water stays smooth and full of tiny bubbles for a while
float Track = max(Here.b + 0.03 * Beat * Near.b - Step.x * (0.024 * Here.b + 0.003), Under * saturate(-4.0 * Along - 2.0) * saturate(Step.z / 12.0));
// Waves leave the picture without coming back from its edge
float Rim = lerp(1.0 - 0.1 * Beat, 1.0, saturate(min(min(Uv.x, Uv.y), min(1.0 - Uv.x, 1.0 - Uv.y)) / (24.0 * Texel)));
return float3(clamp(Height * Rim, -500.0, 500.0), clamp(Speed * Rim, -3000.0, 3000.0), saturate(Track));
