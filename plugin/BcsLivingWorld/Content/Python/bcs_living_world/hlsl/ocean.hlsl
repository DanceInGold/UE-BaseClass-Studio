// Surface of the sea for the shading model Single Layer Water.
// In: P (cm from Origin, before the waves), Camera (cm from Origin), Eyeward (to the camera), Depth (cm), Under (water between surface and ground along the view, cm),
//     Waves, State (wind, chop, rain, shelter), WindWay (x, y, time), Small A to C, Turn A to C, FoamPlace, Ship, ShipSize, Trails, Ripples (volume), Foam
// Out: base color, Coverage (foam), Rough, WorldNormal, Lift (more scattering), Behind (light on the ground)
float4 Waves[32] = { WAVES };
float4 Trails[12] = { TRAILS };
float Wind = State.x, Chop = State.y, Rain = State.z, Shelter = State.w, Time = WindWay.z;
float Facing = saturate(Eyeward.z);
// Size of a pixel on the water, much longer in the direction of view than across
float Pixel = Depth * 0.0007;
float PixelLong = Pixel / max(Facing, 0.03);
float2 Slope = float2(0, 0);
float Pinch = 0.0, PinchAll = 0.0, Height = 0.0, HeightAll = 0.0, Lost = 0.0;
for (int I = 0; I < 32; ++I)
{
	float4 W = Waves[I];
	float K = max(length(W.xy), 0.000001);
	float Keep = saturate(6.2831853 / (K * PixelLong) * 0.4 - 0.8);
	float S, C;
	sincos(dot(W.xy, P.xy) + W.w, S, C);
	Slope += W.xy * (W.z * S * Keep);
	float Steep = W.z * K;
	Pinch += Steep * Chop * C * Keep;
	PinchAll += Steep * Steep * Chop * Chop * 0.5;
	Height += W.z * C * Keep;
	HeightAll += W.z * W.z * 0.5;
	Lost += Steep * Steep * 0.5 * (1.0 - Keep * Keep);
}
// Cat's paws: gusts roughen the water in patches, taken from the slowly drifting foam texture
float2 Place = P.xy * FoamPlace.z + FoamPlace.xy;
float Patch = Texture2DSampleLevel(Foam, FoamSampler, Place / 16.0, 0).a * 0.6 + Texture2DSampleLevel(Foam, FoamSampler, Place.yx / 4.0, 0).a * 0.4;
float SmallAll = (0.0025 + 0.0036 * Wind) * lerp(0.45, 1.35, Patch) * lerp(0.7, 1.0, Shelter);
float Sigma = sqrt(SmallAll / 3.0);
float4 Layers[3] = { SmallA, SmallB, SmallC };
float4 Turns[3] = { TurnA, TurnB, TurnC };
float Froth = 0.0;
for (int L = 0; L < 3; ++L)
{
	float2 T = Turns[L].xy;
	float2 Q = float2(P.x * T.x + P.y * T.y, -P.x * T.y + P.y * T.x) * Layers[L].z + Layers[L].xy;
	float Level = clamp(log2(max(sqrt(Pixel * PixelLong) * Layers[L].z * 128.0, 0.001)) + 0.3, 0.0, 6.0);
	float4 Data = Texture3DSampleLevel(Ripples, RipplesSampler, float3(Q, Layers[L].w), Level);
	float2 D = (Data.rg - 0.5) * 8.0 * Sigma;
	Slope += float2(D.x * T.x - D.y * T.y, D.x * T.y + D.y * T.x);
	Froth += Data.a / 3.0;
	Lost += SmallAll / 3.0 * saturate(Level / 5.0);
}

// Rings of rain drops close to the camera
float RainNear = saturate(Rain * 1.3) * (1.0 - saturate((Depth - 700.0) / 2600.0));
if (RainNear > 0.01)
{
	for (int R = 0; R < 3; ++R)
	{
		float2 Q = P.xy / (19.0 + 9.0 * R) + R * 7.7;
		float2 Cell = floor(Q);
		float Seed = Lw.Hash(Cell + R * 13.0);
		float Age = frac(Time * (1.3 + 0.3 * R) + Seed);
		float2 To = frac(Q) - 0.5 - (float2(Lw.Hash(Cell + 3.1), Lw.Hash(Cell + 9.4)) - 0.5) * 0.4;
		float D = length(To);
		float Ring = sin((D - Age * 0.42) * 62.0) * exp(-pow((D - Age * 0.42) * 17.0, 2.0)) * (1.0 - Age) * step(Lw.Hash(Cell + floor(Time * (1.3 + 0.3 * R) + Seed)), 0.25 + 0.75 * Rain);
		Slope += To / max(D, 0.02) * Ring * 0.55 * RainNear;
	}
}

// White caps where the crests pinch together, the more the harder it blows
float Pinched = Pinch / max(sqrt(PinchAll), 0.02);
float Limit = clamp(3.75 - 0.125 * Wind, 0.75, 4.0);
float Cap = 0.85 * Lw.Soft(Limit - 0.55, Limit + 1.0, Pinched + (Froth - 0.5) * 1.6 + (Patch - 0.5) * 0.9) * Lw.Soft(4.0, 8.5, Wind);
// Old foam stays behind as thin threads
float Old = Lw.Soft(9.0, 26.0, Wind) * saturate(0.35 + 0.35 * Pinched) * lerp(0.4, 1.2, Patch);
float FoamLevel = clamp(log2(max(sqrt(Pixel * PixelLong) * FoamPlace.z * 512.0, 0.001)), 0.0, 8.0);
float4 Web = Texture2DSampleLevel(Foam, FoamSampler, Place, FoamLevel);
float4 Web2 = Texture2DSampleLevel(Foam, FoamSampler, Place.yx * 3.0 + 0.37, FoamLevel + 1.5);

// Wake: every point of the way grows wider and calms down
float Wake = 0.0;
for (int J = 0; J < 11; ++J)
{
	float4 A = Trails[J], B = Trails[J + 1];
	if (A.w + B.w > 0.01)
	{
		float2 Line = B.xy - A.xy;
		float H = saturate(dot(P.xy - A.xy, Line) / max(dot(Line, Line), 1.0));
		float Age = lerp(A.z, B.z, H);
		float Wide = ShipSize.y * (0.75 + 0.05 * Age) + 40.0;
		float D = length(P.xy - A.xy - Line * H) / Wide;
		float Edge = 0.55 * Lw.Soft(0.35, 0.0, abs(D - 0.95)) + Lw.Soft(1.05, 0.25, D);
		Wake = max(Wake, Edge * lerp(A.w, B.w, H) * exp(-Age * 0.055));
	}
}
// The hull itself pushes water aside, most at the bow
float2 To = P.xy - Ship.xy;
float2 Own = float2(To.x * Ship.z + To.y * Ship.w, -To.x * Ship.w + To.y * Ship.z);
float2 Hull = max(abs(Own) - ShipSize.xy * float2(0.94, 0.86), 0.0);
float Beside = length(Hull);
float Going = saturate(ShipSize.z / 700.0);
float Bow = lerp(0.35, 1.0, saturate(Own.x / max(ShipSize.x, 1.0)));
Wake = max(Wake, exp(-Beside / (60.0 + 190.0 * Going * Bow)) * (0.18 + 0.95 * Going * Bow));

// Surf: foam comes in bands towards the beach
float Deep = Under * max(Facing, 0.12);
float Band = 0.5 + 0.5 * sin(Deep * 0.035 + Time * 0.8 + Patch * 6.0);
float Surf = Under < 90000.0 ? Lw.Soft(150.0 + 110.0 * Shelter, 15.0, Deep) * lerp(0.35, 1.0, Band * Band) + Lw.Soft(28.0, 4.0, Deep) : 0.0;

float Amount = saturate(Cap + Surf * 0.95 + Wake * 0.9);
float Cloth = Web.r * 0.65 + Web2.r * 0.35;
// Little foam is torn into threads, much foam closes, but the pattern always stays visible
float Low = lerp(0.80, 0.08, pow(Amount, 0.55));
float White = Lw.Soft(Low, Low + 0.38, Cloth + (Web.g - 0.43) * 0.35) * Lw.Soft(0.02, 0.25, Amount);
White = max(White, Old * Web.g * 0.42);
White = max(White, Wake * Web.g * 0.5);
// Far away one pixel covers the whole pattern, there only the share counts
White = lerp(White, Amount * 0.55 + Old * 0.12, saturate((FoamLevel - 3.0) / 4.0));
Coverage = saturate(White) * 0.93;

// Under a grazing look only the sides of the waves that face the camera can be seen
float3 N = normalize(float3(Slope, max(1.0 - Pinch * 0.6, 0.35)));
N = normalize(N + Eyeward * max(0.0, 0.04 - dot(N, Eyeward)));
N = normalize(lerp(N, float3(0, 0, 1), saturate(Depth / 9000000.0)));
WorldNormal = normalize(lerp(N, float3(0, 0, 1), Coverage * 0.35));
float Spread = sqrt(2.0 * max(Lost, 0.0) + 0.0016);
Rough = lerp(clamp(sqrt(Spread) * 0.62, 0.045, 0.40), 0.75, Coverage);
// Thin crests let more light through and look greener
float Crest = saturate(Height / max(sqrt(HeightAll) * 2.6, 20.0));
float Trough = saturate(-Height / max(sqrt(HeightAll) * 2.6, 20.0));
Lift = lerp(1.0, 0.55, Trough) + 1.9 * Crest * Crest + 2.6 * saturate(Cap + Wake * 0.7) + 0.5 * Froth;
float Light = Texture2DSampleLevel(Foam, FoamSampler, Place * 5.0 + Slope * 0.4, 0).b * Texture2DSampleLevel(Foam, FoamSampler, Place.yx * 4.3 - Slope * 0.4 + Time * 0.013, 0).b;
Behind = lerp(1.0, 0.72 + 2.2 * Light, Lw.Soft(900.0, 60.0, Deep) * Lw.Soft(4000.0, 1200.0, Depth));
return lerp(float3(0.02, 0.05, 0.06), float3(0.82, 0.86, 0.88), Coverage);
