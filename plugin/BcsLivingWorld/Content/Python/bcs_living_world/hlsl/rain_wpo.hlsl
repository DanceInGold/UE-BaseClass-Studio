// Puts the drops into a box around the camera and stretches them along their way.
// In: Corner (uv0), Seed (0 to 1, place in the box), Rand, Way (shift of the box, cm), Eye (camera, cm from Origin), Velocity (cm/s), State (amount, snow, daylight, time),
//     Grid (center, 1/size), Space (ship x, y, cos, sin), Roof (height of the ship), Cover (heights of decks and roofs). Out: offset in cm
float3 Old = (Seed - 0.5) * 2000.0 + float3(0.0, (Corner.x * 2.0 - 1.0) * 1.2, Corner.y * 30.0);
float Amount = State.x, Snow = State.y;
if (Rand > Amount * 1.05) return -Old + float3(0, 0, -100000.0);
float3 Rel = frac(Seed + Way / 2000.0) * 2000.0 - 1000.0;
if (Snow > 0.02)
{
	float Turn = State.w * (1.1 + Rand) + Rand * 40.0;
	Rel.xy += float2(sin(Turn), cos(Turn * 0.83)) * 26.0 * Snow;
}
// No rain below a roof or in a cabin: the map of heights sails along with the ship
float2 To = Eye.xy + Rel.xy - Space.xy;
float2 Own = float2(To.x * Space.z + To.y * Space.w, -To.x * Space.w + To.y * Space.z);
float2 Uv = (Own - Grid.xy) * Grid.z + 0.5;
if (all(Uv > 0.0) && all(Uv < 1.0))
{
	float High = Texture2DSampleLevel(Cover, CoverSampler, Uv, 0).r + Roof;
	if (Eye.z + Rel.z < High) return -Old + float3(0, 0, -100000.0);
}
float Far = length(Rel);
float3 Toward = Rel / max(Far, 1.0);
float3 Fall = normalize(Velocity);
bool bFlake = frac(Rand * 7.31) < Snow;
float3 Side = normalize(cross(Fall, Toward) + float3(0.0001, 0, 0));
float Long = bFlake ? 1.5 : length(Velocity) * 0.022 * (0.7 + 0.6 * frac(Rand * 13.7));
float Wide = bFlake ? 0.75 : 0.10;
// Far drops get a little wider, or they would flicker between two pixels
Wide = max(Wide, Far * 0.00055);
if (bFlake) { Side = normalize(cross(Toward, float3(0, 0, 1))); Fall = cross(Side, Toward); }
return Rel + Side * ((Corner.x * 2.0 - 1.0) * Wide) - Fall * (Corner.y * Long) - Old;
