// Moves the grid. The 32 waves are the same numbers the ships float with, so boats and surface always fit together.
// In: P (cm from Origin), Camera (cm from Origin), Wave0 to Wave31 (kx, ky, amplitude, phase), State (wind, chop, rain, shelter). Out: offset in cm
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
return Offset;
