// Drops and mist the bow throws up. Every quad of SM_LW_BowSpray is one puff that flies by itself: nothing is counted on the processor. In the space of the ship.
// In: Corner (0 to 1), SeedA and SeedB (random), Size and Tall (see bow.hlsl), HullShape, HullSpan, HullLean and Root (see bow_wpo.hlsl), Eye (camera in the space of the ship, cm), Water (height of the water in the space of the ship in cm: at the stem, at the crest right and left),
//     Fly (age in s, for spray that goes on in flights, see SprayFlight in LivingBow.h, height it is thrown to in cm, share of the puffs, 0 goes on and on, 1 once, negative: it ends, no new drops since this clock), Air (wind over the deck in the space of the ship in cm/s, share to the right and to the left)
// Out: offset in cm in the space of the ship, Life (0 to 1)
float3 Model = float3(-3000.0 * SeedA.x, 3000.0 * SeedA.y - 1500.0, 800.0 * SeedB.x) + float3(0.0, Corner - 0.5) * 20.0;
float Side = SeedB.y < 0.5 ? -1.0 : 1.0;
float Dice = frac(SeedB.y * 2.0), Kind = frac(SeedA.x * 7.31 + SeedB.x * 3.77);
float Much = Fly.z * (Side > 0.0 ? Air.z : Air.w);
float Part = lerp(0.35, 1.0, Dice * lerp(1.0, Kind, 0.5));
float Up = sqrt(2.0 * 981.0 * max(Fly.y, 1.0)) * Part;
// Back on the water after this time, the fine ones float away before
float Share = Part * lerp(0.7, 1.05, SeedA.y);
float Long = clamp(2.0 * sqrt(2.0 * 981.0 * max(Fly.y, 1.0)) / 981.0, 0.5, 3.5) * Share;
// After an impact it flies when the sheet has come up
float Clock = Fly.w > 0.5 ? (Fly.x - 0.12 - 0.45 * SeedA.x) / Long : frac(Fly.x / Share + SeedA.y + SeedB.x);
if (Fly.w < 0.0 && Fly.x - Clock * Share > -Fly.w) Much = 0.0;
Life = saturate(Clock);
float T = Life * Long;
// Most of it at the crest, some at the stem
float Back = Size.y * (Fly.w > 0.5 ? 1.4 * SeedB.x : (SeedB.x < 0.12 ? 2.0 * SeedB.x : 0.30 + 1.3 * (SeedB.x - 0.12)));
// The same place as the sheet in bow_wpo.hlsl
float Level = lerp(Water.x, Side > 0.0 ? Water.y : Water.z, Back / Size.y);
float X = Bow.Stem(HullShape, HullShapeSampler, -HullLean.x, HullSpan) - Back;
float2 Crest = Side > 0.0 ? Tall.xz : Tall.yw;
float Low = Bow.Skin(HullShape, HullShapeSampler, X, Level + HullLean.x, Side, HullLean, HullSpan);
float Flare = max(Bow.Skin(HullShape, HullShapeSampler, X, Level + HullLean.x + Crest.x * Bow.Rise(Back, Size), Side, HullLean, HullSpan) - Low, 0.0);
float2 Cut = Bow.Section(Back, 0.42, Crest, Flare, Size);
Low += Cut.x;
float Throw = Fly.w > 0.5 ? lerp(0.6, 1.2, SeedA.x) : lerp(0.15, 0.55, SeedA.x) * lerp(1.0, 1.8, saturate(Crest.y - 1.0));
float Drift = lerp(0.35, 1.0, Kind) * T * T * 0.9 / (1.0 + T);
float3 At = float3(X + Air.x * Drift, Side * (Low + 10.0 + Up * Throw * T) + Air.y * Drift, Level + Cut.y * 0.92 + Up * T - 490.5 * T * T);
// It does not go through the hull
At.y = Side * max(At.y * Side, Bow.Skin(HullShape, HullShapeSampler, At.x, At.z + HullLean.x, Side, HullLean, HullSpan) * step(At.x, Bow.Stem(HullShape, HullShapeSampler, At.z - At.x * HullLean.y, HullSpan)) + 10.0);
float Wide = lerp(8.0, 20.0, Kind) * lerp(0.6, 2.0, sqrt(Life)) * lerp(0.8, 1.5, saturate(Fly.y / 700.0));
float3 To = normalize(Eye - At);
float3 Right = normalize(cross(float3(0, 0, 1), To) + float3(0.0001, 0, 0));
float3 High = cross(To, Right);
// Fast drops are drawn out along their way
float3 Way = float3(Air.x * 0.4, Side * Up * 0.3, Up - 981.0 * T);
float2 Seen = float2(dot(Way, Right), dot(Way, High));
float Long2 = length(Seen);
Seen = Long2 > 1.0 ? Seen / Long2 : float2(0, 1);
float2 C = (Corner - 0.5) * 2.0 * Wide * float2(1.0, 1.0 + 0.9 * saturate(Long2 / 900.0));
float2 Turned = Seen.yx * float2(1.0, -1.0) * C.x + Seen * C.y;
// Those that are not wanted now have no size
float Shown = step(frac(SeedA.y * 5.13 + SeedB.y * 3.1), Much) * step(0.0001, Clock) * step(Clock, 0.9999);
At += (Right * Turned.x + High * Turned.y) * Shown;
return At + float3(-Root, 0.0, HullLean.x) - Model;
