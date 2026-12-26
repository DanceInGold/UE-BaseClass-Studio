// Moves the grid. The 32 waves are the same numbers the ships float with, so boats and surface always fit together.
// In: P (cm from Origin), Camera (cm from Origin), Wave0 to Wave31 (kx, ky, amplitude, phase), State (wind, chop, rain, shelter),
//     SimPlace (center x, y, 1/size, strength), SimHeight (cm per pressure, most), SimPress,
//     WakePlace (center x, y, 1/size, 0 is off), WakeRise (strength of what is above and of what is below the level of the water), WakeMap (height), Hull (center x, y, direction), HullShape and HullSpan (see hull.hlsl), HullLean (height of the ship, lean to the front and to the right). Out: offset in cm
float Far = length(P - Camera);
float Cell = max(32.0, Far * 0.0123);
float4 Waves[32] = { WAVES };
float3 Offset = float3(0, 0, 0);
for (int I = 0; I < 32; ++I)
{
	float4 W = Waves[I];
	float K = max(length(W.xy), 0.000001);
	// A wave needs at least two cells of the grid, shorter ones only live in the normal
	float Keep = saturate(6.2831853 / (K * Cell) * 0.5 - 1.0);
	float S, C;
	sincos(dot(W.xy, P.xy) + W.w, S, C);
	Offset.z += W.z * C * Keep;
	Offset.xy -= W.xy / K * (W.z * State.y * S * Keep);
}
// The waves also push the surface sideways. What belongs to the ship is looked up where the water ends up, or it would sit a meter beside the hull
float2 Spot = P.xy + Offset.xy;
if (SimPlace.w > 0.0)
{
	float2 Uv = (Spot - SimPlace.xy) * SimPlace.z + 0.5;
	float2 Rim = min(Uv, 1.0 - Uv);
	float Inside = SimPlace.w * saturate(min(Rim.x, Rim.y) * 6.0);
	if (Inside > 0.001)
	{
		float Rise = Texture2DSampleLevel(SimPress, SimPressSampler, Uv, 0).r * SimHeight.x;
		Rise *= Rise < 0.0 ? WakeRise.y : 1.0;
		// Soft limit, the surface may bulge but never shoot up
		Offset.z += SimHeight.y * Rise / (SimHeight.y + abs(Rise)) * Inside;
	}
}
if (WakePlace.w > 0.0)
{
	float2 Uv = (Spot - WakePlace.xy) * WakePlace.z + 0.5;
	if (min(Uv.x, Uv.y) > 0.0 && max(Uv.x, Uv.y) < 1.0)
	{
		// Inside of the hull the water stays flat, or it would rise into the lower decks
		float2 L = Body.Local(Spot, Hull);
		float Side = Body.Outside(HullShape, HullShapeSampler, L, Offset.z - HullLean.x - dot(L, HullLean.yz), HullSpan);
		Offset.z += Lw.Raise(Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv, 0).r, WakeRise.xy) * Lw.Soft(-350.0, -60.0, Side);
	}
}
return Offset;
