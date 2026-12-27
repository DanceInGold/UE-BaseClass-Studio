// Puts the strip SM_LW_BowWave around the bow. All in the space of the ship, turned only by its course: the engine then knows how fast the sheet moves.
// The water under it is the same as in ocean_wpo.hlsl, so both always meet.
// In: Uv (way behind the stem 0 to 1, from the hull to the foot 0 to 1), Side (1 right, -1 left), Size (see bow.hlsl), Tall (height of the crest right and left in cm, how far it goes outward right and left), Hull (center x, y, direction),
//     HullShape and HullSpan (see hull.hlsl), HullLean (height of the ship above the sea, lean to the front and to the right), State (wind, chop), WakePlace, WakeRise, WakeMap (see ocean_wpo.hlsl), Flow and Foam (see bow_wave.hlsl), Root (the model stands this far in front of the middle of the ship, on the calm sea, cm)
// Out: offset in cm along the ship, to its right and up
float4 Waves[32] = { WAVES };
// The strip as it is in the model, see bowWave in scripts/living-world/misc.mjs
float3 Model = float3(-6000.0 * Uv.x, Side * 1500.0 * Uv.y, 500.0 * Uv.y);
// Closer together at the stem, there it bends most
float Back = Size.z * Uv.x * lerp(0.35, 1.0, Uv.x);
float2 High = Side > 0.0 ? Tall.xz : Tall.yw;
float Crest = High.x * Bow.Rise(Back, Size);
float X = Bow.Stem(HullShape, HullShapeSampler, -HullLean.x, HullSpan) - Back;
float Low = Bow.Skin(HullShape, HullShapeSampler, X, 0.0, Side, HullLean, HullSpan);
float Flare = max(Bow.Skin(HullShape, HullShapeSampler, X, Crest, Side, HullLean, HullSpan) - Low, 0.0);
float2 Cut = Bow.Surface(Foam, FoamSampler, Back, Uv.y, Side, High, Flare, Size, Flow);
float2 L = float2(X, Side * (Low + Cut.x + 4.0));
float2 Spot = Hull.xy + Hull.zw * L.x + float2(-Hull.w, Hull.z) * L.y;
// The waves also push the water sideways: look for the place that ends up here
float2 P = Spot;
float Water = 0.0;
for (int Turn = 0; Turn < 3; ++Turn)
{
	float2 Push = float2(0, 0);
	Water = 0.0;
	for (int I = 0; I < 32; ++I)
	{
		float4 W = Waves[I];
		float S, C;
		sincos(dot(W.xy, P) + W.w, S, C);
		Water += W.z * C;
		Push -= W.xy / max(length(W.xy), 0.000001) * (W.z * State.y * S);
	}
	P = Spot - Push;
}
float Own = 0.0;
if (WakePlace.w > 0.0)
{
	float2 Uv2 = (Spot - WakePlace.xy) * WakePlace.z + 0.5;
	if (min(Uv2.x, Uv2.y) > 0.0 && max(Uv2.x, Uv2.y) < 1.0) Own = Lw.Raise(Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv2, 0).r, WakeRise.xy);
}
// The own waves already lift the water at the bow. The crest counts from the calm sea, only the foot goes down to the water that is there
float Z = Water + max(Cut.y, Own + min(Cut.y, 0.0));
// In waves the water stands at another height of the hull, so the sheet leaves it at another place
float Lift = max(Water, Own);
Low = Bow.Skin(HullShape, HullShapeSampler, X, Lift, Side, HullLean, HullSpan);
Flare = max(Bow.Skin(HullShape, HullShapeSampler, X, max(Lift, Water + Crest), Side, HullLean, HullSpan) - Low, 0.0);
// Nowhere inside of the hull
float Wide = Bow.Skin(HullShape, HullShapeSampler, X, Z, Side, HullLean, HullSpan);
L.y = Side * (max(Low + Bow.Surface(Foam, FoamSampler, Back, Uv.y, Side, High, Flare, Size, Flow).x, Wide) + 4.0);
return float3(L.x - Root, L.y, Z) - Model;
