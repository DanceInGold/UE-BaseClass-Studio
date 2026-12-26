// Wind. In: Info (kind, weight), Part (random, shade), Tree (random number), Place (0 to 1 over 90 m), Time, Wind (direction x, y, speed m/s), VertexNormal. Out: offset in cm
float Weight = Info.y;
if (Weight <= 0.001) return float3(0, 0, 0);
const float Turn = 6.2831853;
float Speed = Wind.z;
float2 Way = Wind.xy;
// Gusts run over the forest, every place feels them a little later
float Gust = 0.55 + 0.45 * sin(Turn * (Place.x * 2.0 + Place.y) - Time * (0.7 + Speed * 0.03)) * sin(Turn * (Place.y * 2.0 - Place.x) - Time * 0.41);
float Strength = saturate(Speed / 26.0);
float Swing = sin(Time * (0.9 + 0.5 * Tree) + Tree * 31.0);
float Lean = Strength * (26.0 + 85.0 * Strength) * Gust * (1.0 + 0.35 * Swing);
float3 Offset = float3(Way * Lean, -Lean * 0.12) * Weight;
// Leaves flutter faster than branches
if (Info.x > 0.5 && Info.x < 5.5)
{
	float Flutter = sin(Time * (5.0 + 5.0 * Part.x + Speed * 0.12) + Part.x * 57.0 + Tree * 9.0);
	Offset += VertexNormal * Flutter * Weight * (0.8 + 9.0 * Strength * Gust);
	Offset += float3(-Way.y, Way.x, 0.35) * sin(Time * 2.3 + Part.x * 23.0) * Weight * 7.0 * Strength;
}
return Offset;
