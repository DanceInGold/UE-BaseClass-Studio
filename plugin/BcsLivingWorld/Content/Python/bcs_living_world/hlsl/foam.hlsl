// One step of the foam a ship leaves on the water, drawn from one picture into the next. There are two such pictures, see LivingFoam.cpp: the foam beside
// the hull, and the long trail behind the stern. Both are made from the measured hull alone, so left and right are the same, and what is made stays
// where it is while the ship goes on: after a turn the trail still shows the turn, and new foam lies straight behind the ship.
// In: Uv, Before (foam 0 to 1), Shift (uv to the same place in the picture before, size of a pixel in uv, 1 = start empty), Hull (place in pixels, direction),
//     HullShape and HullSpan (see hull.hlsl), HullLook (size of a pixel in cm, height of the water, stern and bow in cm),
//     Wide (cm beside the hull at the stern and at the bow, from and to: part of the ship that makes foam, 0 is the stern),
//     Under (this far inside of the hull foam is made as well, cm),
//     Life (strength of new foam, share of the fresh foam that stays, loss of all foam, how far its edge moves in 3 pixels), Eddy (x, y and size of a pixel in the noise, pixels per step), Foam (noise in alpha), Seed (another number from 0 to 100 every frame),
//     Tear (direction of the wind, 1 / how far it draws the holes out, 0 to 1 how much the sea tears the foam apart), Bow (foam other systems make at the bow, left and right)
// Out: foam
float Texel = Shift.z;
float2 At = Uv + Shift.xy;
float2 Q = Uv / Texel * Eddy.z + Eddy.xy;
// The sea tears the foam apart: some places lose it fast, others keep it long, so holes open and grow until only patches and threads are left. The holes
// belong to the water. Three sizes, none of them a multiple of another, so the trail never repeats itself,
// and most of them smaller than the trail is wide, or they would cut it into pieces
float2 W = float2(dot(Q, Tear.xy) * Tear.z, dot(Q, float2(-Tear.y, Tear.x)));
float Hole = Texture2DSampleLevel(Foam, FoamSampler, W * 1.57 + 0.13, 1.0).a * 0.14 + Texture2DSampleLevel(Foam, FoamSampler, W * float2(3.7, -3.7) + 0.57, 2.0).a * 0.48
	+ Texture2DSampleLevel(Foam, FoamSampler, W * 8.3 + 0.29, 3.0).a * 0.38;
Hole = smoothstep(0.30, 0.66, Hole);
float Old = 0.0;
if (Shift.w < 0.5 && min(At.x, At.y) > Texel && max(At.x, At.y) < 1.0 - Texel)
{
	float2 Ring = Texel * float2(3.0, 0.0);
	float4 Four = float4(Texture2DSampleLevel(Before, BeforeSampler, At + Ring.xy, 0).r, Texture2DSampleLevel(Before, BeforeSampler, At - Ring.xy, 0).r,
		Texture2DSampleLevel(Before, BeforeSampler, At + Ring.yx, 0).r, Texture2DSampleLevel(Before, BeforeSampler, At - Ring.yx, 0).r);
	float Around = dot(Four, 0.25);
	float Most = max(max(Four.x, Four.y), max(Four.z, Four.w));
	// Small eddies tear its edges, only while it is fresh. If they went on, they would wind the old trail into a row of balls. They follow the slopes of a
	// noise, so they only turn the foam and never push all of it to one side
	float2 E = float2(1.0 / 64.0, 0.0), Q3 = Q * 2.7;
	float2 Turn = float2(Texture2DSampleLevel(Foam, FoamSampler, Q3 + E.yx, 3.0).a - Texture2DSampleLevel(Foam, FoamSampler, Q3 - E.yx, 3.0).a,
		Texture2DSampleLevel(Foam, FoamSampler, Q3 - E.xy, 3.0).a - Texture2DSampleLevel(Foam, FoamSampler, Q3 + E.xy, 3.0).a);
	Old = Texture2DSampleLevel(Before, BeforeSampler, At - Turn * (8.0 * Eddy.w * Texel * saturate(Around * 2.5 - 0.75)), 0).r;
	// Its edge moves outward, the fresher the foam the faster. Blurring it instead would only thin it out, the trail would look narrower the older it is
	Old += max(Most - Old, 0.0) * min(Life.w * Most * lerp(1.0, 2.0 - 2.0 * Hole, Tear.w), 0.5);
	Old = lerp(Old, Around, 0.15 * Life.w);
	// Fresh white water calms down soon, the threads that are left stay much longer
	Old = max(min(Old, lerp(0.55, Old, Life.y)) - Life.z * lerp(1.0, lerp(0.35, 2.6, Hole * Hole), Tear.w), 0.0);
}
float2 L = Body.Local(Uv / Texel, Hull) * HullLook.x;
float Along = (L.x - HullLook.z) / (HullLook.w - HullLook.z);
float Side = Body.Outside(HullShape, HullShapeSampler, L, HullLook.y, HullSpan);
float Uneven = Texture2DSampleLevel(Foam, FoamSampler, Q.yx * 1.7 + 0.31, 2.0).a * 0.6 + Texture2DSampleLevel(Foam, FoamSampler, Q * 0.43 + 0.17, 2.0).a * 0.4;
float Reach = lerp(Wide.x, Wide.y, saturate(Along)) * lerp(0.3, 1.7, Uneven);
// Closed at the hull, thin at the outer edge
float New = saturate(1.6 * (1.0 - Side / max(Reach, 1.0))) * saturate(2.0 + Side / Under) * saturate((Along - Wide.z) * 40.0) * saturate((Wide.w - Along) * 14.0);
float Thrown = lerp(Bow.x, Bow.y, saturate(0.5 + L.y / (HullLook.x * 4.0))) * smoothstep(0.6, 0.85, Along);
float Result = max(Old, New * max(Life.x, Thrown));
// The picture stores 11 bits of a number. What the foam loses in one frame is less than that, so the graphics card would round it to nothing or to four
// times as much, depending on the frame rate. A dice decides instead whether a step is lost, on average that is right
float Bit = exp2(floor(log2(max(Result, 0.00001))) - 10.0);
float Dice = frac(52.9829189 * frac(dot(floor(Uv / Texel) + Seed * 61.0, float2(0.06711056, 0.00583715))));
return floor(Result / Bit + Dice) * Bit;
