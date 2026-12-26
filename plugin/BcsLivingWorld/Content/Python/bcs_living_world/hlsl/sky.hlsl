// Stars from the real catalog, Milky Way, moon with its real phase, sun and thin high clouds.
// In: Ray (from the camera into the sky), Sky (atmosphere), Disk (sun), North, East, Up (turn of the sky), Sun, Moon (w lit share), Night, Clear, SunLight, Time, Stars, Map
float3 D = normalize(Ray);
// Without a moon only the faint glow of the air itself is left. Close to the horizon one looks through more of it
float3 Color = Sky + Disk + float3(0.34, 0.48, 0.72) * (0.00006 * (1.0 + 2.5 * exp(-8.0 * max(D.z, 0.0))) * Night * SunLight);
float Above = Lw.Soft(-0.01, 0.14, D.z);
// Blue hour. The engine only counts the light that is thrown around once or twice, so its sky is already black when the sun is 7 degrees below
// the horizon. A real one is still deep blue then, with a warm band where the sun has gone
float Hour = Lw.Soft(-0.259, -0.139, Sun.z) * (1.0 - Lw.Soft(-0.105, -0.035, Sun.z));
if (Hour > 0.0)
{
	float Low = exp(-7.0 * max(D.z, 0.0));
	float Beside = saturate(dot(normalize(D.xy + 0.0001), normalize(Sun.xy + 0.0001)) * 0.5 + 0.5);
	float Band = Low * Beside * Beside * Beside;
	Color += lerp(float3(0.20, 0.36, 0.78), float3(1.0, 0.56, 0.36), Band * 0.65) * (0.0014 * (0.7 + 0.5 * Low + 1.3 * Band) * Hour * SunLight * lerp(0.5, 1.0, Clear));
}
float3 Air = lerp(float3(0.55, 0.32, 0.14), float3(1, 1, 1), Lw.Soft(0.0, 0.5, D.z));

// Moon, a little larger than in reality so it has a face
float MoonSize = 0.0068;
float3 Me = normalize(Moon.xyz);
float Near = dot(D, Me);
float Hidden = 0.0;
if (Near > 0.9995 && Me.z > -0.05)
{
	float3 Side = normalize(cross(float3(0, 0, 1), Me));
	float3 High = cross(Me, Side);
	float2 Q = float2(dot(D, Side), dot(D, High)) / MoonSize;
	float R2 = dot(Q, Q);
	if (R2 < 1.0)
	{
		float3 N = Side * Q.x + High * Q.y - Me * sqrt(1.0 - R2);
		float Lit = saturate(dot(N, normalize(Sun.xyz)) * 1.6);
		float2 G = float2(dot(N, Side), dot(N, High));
		float Seas = Lw.Soft(0.40, 0.62, Lw.Fbm(G * 2.1 + 4.2));
		float Craters = Lw.Noise(G * 17.0) * 0.14;
		float Edge = Lw.Soft(1.0, 0.94, R2);
		Color += float3(1.0, 0.95, 0.86) * Air * (Lit * (0.95 - 0.42 * Seas + Craters) + 0.012 * Night) * Edge * SunLight * 0.03 * Clear * Above;
		Hidden = Edge;
	}
}
float Glare = pow(saturate(Near), 900.0) * 0.6 + pow(saturate(Near), 90.0) * 0.08;
Color += float3(0.75, 0.85, 1.0) * Glare * Moon.w * Night * SunLight * 0.0009 * Above;

if (Night > 0.001 && D.z > -0.02)
{
	float3 E = North.xyz * D.x + East.xyz * D.y + Up.xyz * D.z;
	// Milky Way along the plane of the galaxy, brightest at its center in Sagittarius
	float Lat = dot(E, float3(-0.8677, -0.1981, 0.4560));
	float Mid = saturate(dot(E, float3(-0.0550, -0.8734, -0.4839)) * 0.5 + 0.5);
	float2 G = E.xy * 3.0 + E.z * float2(1.7, 2.3);
	float Dust = Lw.Fbm(G * 2.4 + 3.0);
	float Way = exp(-Lat * Lat * lerp(60.0, 26.0, Mid * Mid)) * (0.35 + 0.9 * Mid * Mid) * lerp(0.4, 1.25, Lw.Fbm(G * 5.0));
	Way *= 1.0 - 0.75 * exp(-Lat * Lat * 420.0) * Lw.Soft(0.35, 0.65, Dust);
	float3 Light = float3(0.62, 0.70, 0.95) * Way * 0.0011;
	// One cell of the map holds one star. Its neighbors are read too, so none is cut off
	float3 A = abs(E);
	int Axis = A.x > A.y && A.x > A.z ? 0 : (A.y > A.z ? 1 : 2);
	float M = Axis == 0 ? E.x : (Axis == 1 ? E.y : E.z);
	float2 F = Axis == 0 ? E.yz : (Axis == 1 ? E.zx : E.xy);
	float Face = Axis * 2 + (M < 0.0 ? 1 : 0);
	float Cos2 = M * M;
	float2 C = (F / abs(M) * 0.5 + 0.5) * 72.0;
	float2 First = floor(C - 0.5);
	for (int I = 0; I < 4; ++I)
	{
		float2 Cell = First + float2(I & 1, I >> 1);
		if (any(Cell < 0.0) || any(Cell > 71.0)) continue;
		float4 Star = Texture2DSampleLevel(Stars, StarsSampler, float2((Face * 72.0 + Cell.x + 0.5) / 432.0, (Cell.y + 0.5) / 72.0), 0);
		if (Star.b < 0.01) continue;
		float Dist = length(C - Cell - Star.rg);
		float Magnitude = (1.0 - Star.b) * 8.0 - 1.5;
		float Power = pow(10.0, -0.4 * Magnitude);
		float Size = 0.062 + 0.055 * saturate(Power);
		float Twinkle = 1.0 + 0.45 * (1.0 - D.z) * sin(Time * (5.0 + 7.0 * Lw.Hash(Cell + Face)) + 40.0 * Lw.Hash(Cell * 1.7 + 3.0));
		float Bv = Star.a * 2.4 - 0.4;
		float3 Tint = Bv < 0.4 ? lerp(float3(0.62, 0.74, 1.0), float3(1, 1, 1), saturate((Bv + 0.3) / 0.7)) : lerp(float3(1, 1, 1), float3(1.0, 0.62, 0.32), saturate((Bv - 0.4) / 1.3));
		Light += Tint * exp(-Dist * Dist / (Size * Size)) * min(pow(Power, 0.72) * 0.045, 0.07) * Twinkle;
	}
	Color += Light * Air * Night * Clear * Clear * Above * (1.0 - Hidden) * SunLight * lerp(1.0, 0.45, Moon.w * saturate(Me.z * 3.0));
}

// Thin ice clouds far above the weather, lit by the air around them
if (D.z > 0.02)
{
	float2 Q = D.xy / (D.z + 0.10);
	float4 A = Texture2DSampleLevel(Map, MapSampler, Q * 0.10 + Time * 0.00006, 0);
	float4 B = Texture2DSampleLevel(Map, MapSampler, Q.yx * 0.31 + 0.4 + Time * 0.0001, 0);
	float Veil = 0.55 * Lw.Soft(0.55, 1.05, A.b * 0.7 + B.b * 0.45) * Lw.Soft(0.35, 0.7, A.a) * Lw.Soft(0.02, 0.22, D.z) * Clear;
	float Toward = saturate(dot(D, normalize(Sun.xyz)));
	Color += (Sky * 0.9 + dot(Sky, float3(0.3, 0.5, 0.2)) * float3(0.55, 0.5, 0.48)) * Veil * (0.55 + 1.7 * pow(Toward, 6.0));
}
return Color;
