// Mist that lies on the water, drifts with the wind and gives way to the ship. A volume for the volumetric fog.
// In: P (cm from Origin, z above the sea), Eye (camera, cm from Origin), Place (x, y, z of the noise, 1/size), State (extinction in 1/m, height in cm, how torn, reach in cm),
//     Detail (volume), SimPlace (center x, y, 1/size, strength), SimFlow (speed x, y, density), SimPush (cm per speed). Out: extinction, White (albedo)
White = 0.96;
float High = max(P.z, 0.0);
float Away = length(P.xy - Eye.xy);
if (State.x <= 0.0 || Away > State.w) return 0.0;
float2 Push = float2(0, 0);
float Parted = 0.0;
if (SimPlace.w > 0.0)
{
	float2 Uv = (P.xy - SimPlace.xy) * SimPlace.z + 0.5;
	float2 Rim = min(Uv, 1.0 - Uv);
	float Inside = SimPlace.w * Lw.Soft(0.0, 0.15, min(Rim.x, Rim.y));
	float4 Flow = Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv, 0);
	Push = clamp(Flow.xy * SimPush, -1500.0, 1500.0) * Inside;
	Parted = saturate(Flow.z) * Inside * exp(-High / 400.0);
}
float2 Q = P.xy - Push;
// Wide banks, and in them wisps that rise and turn
float Bank = Texture3DSampleLevel(Detail, DetailSampler, float3(Q * Place.w * 0.21 + Place.xy * 0.21, Place.z * 0.3), 0).r;
float3 Wisps = Texture3DSampleLevel(Detail, DetailSampler, float3(Q * Place.w + Place.xy + Bank * 0.15, High * Place.w * 1.6 - Place.z), 0).rgb;
float Wisp = Wisps.r * 0.6 + Wisps.g * 0.28 + Wisps.b * 0.12;
float Rise = State.y * lerp(0.45, 1.6, Bank);
float Body = exp(-High / Rise);
float Torn = saturate((Wisp * 0.62 + Bank * 0.55 - State.z * lerp(0.42, 1.05, saturate(High / (Rise * 2.0)))) / 0.42);
float Edge = saturate((State.w - Away) / (State.w * 0.35)) * saturate((length(P - Eye) - 250.0) / 900.0);
return State.x * Body * Torn * Edge * (1.0 - 0.75 * Parted);
