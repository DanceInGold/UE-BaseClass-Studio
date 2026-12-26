// Surface of the sea for the shading model Single Layer Water.
// In: P (cm from Origin, before the waves), Camera (cm from Origin), Eyeward (to the camera), Depth (cm), Under (water between surface and ground along the view, cm),
//     Waves, State (wind, chop, rain, shelter), WindWay (x, y, time), Small A to C, Turn A to C, FoamPlace, FoamAmount, SunWay (to the sun), Ripples (volume), Foam,
//     SimPlace (center x, y, 1/size, strength), SimLook (cm per pressure, push, unused, texel in uv), SimRise (exaggeration, most in cm), SimFlow (speed x, y, density),
//     SimPress (pressure), Map (weather map of the clouds), MapPlace, CloudSky (clouds, height of their middle in cm, strength of their shade),
//     Hull (center x, y, direction of the ship), HullShape and HullSpan (see hull.hlsl), HullLean (height of the ship, lean to the front and to the right, 1 in deep water), WakePlace (center x, y, 1/size, 0 is off), WakeRise (strength of what is above and of what is below the level of the water), WakeLook (texel in uv, exaggeration, 1/height of the waves in cm), WakeMap (height, speed, track),
//     Lace (threads of foam), LacePlace (x, y, 1/size of the pattern in cm, contrast), LaceLook (strength, how dense foam has to be, flow, width at the hull in cm), LaceShare (amount, size of the texture),
//     SideFoam and TrailFoam (foam beside the hull and behind the stern), SidePlace and TrailPlace (center x, y, 1/size, amount)
// Out: base color, Coverage (foam), Rough, WorldNormal, Lift (more scattering), Thick (all of the water denser), Behind (light on the ground), Phase (see the end)
float4 Waves[32] = { WAVES };
float Wind = State.x, Chop = State.y, Rain = State.z, Shelter = State.w, Time = WindWay.z;
float Facing = saturate(Eyeward.z);
// Size of a pixel on the water, much longer in the direction of view than across
float Pixel = Depth * 0.0007;
float PixelLong = Pixel / max(Facing, 0.03);
float2 Slope = float2(0, 0);
// Where the waves push the water sideways, see ocean_wpo.hlsl
float2 Spot = P.xy;
float Pinch = 0.0, PinchAll = 0.0, Height = 0.0, HeightAll = 0.0, Lost = 0.0;
for (int I = 0; I < 32; ++I)
{
	float4 W = Waves[I];
	float K = max(length(W.xy), 0.000001);
	float Keep = saturate(6.2831853 / (K * PixelLong) * 0.4 - 0.8);
	float S, C;
	sincos(dot(W.xy, P.xy) + W.w, S, C);
	Slope += W.xy * (W.z * S * Keep);
	Spot -= W.xy / K * (W.z * Chop * S * Keep);
	float Steep = W.z * K;
	Pinch += Steep * Chop * C * Keep;
	PinchAll += Steep * Steep * Chop * Chop * 0.5;
	Height += W.z * C * Keep;
	HeightAll += W.z * W.z * 0.5;
	Lost += Steep * Steep * 0.5 * (1.0 - Keep * Keep);
}
// Water simulation around the ship, if there is one. Its pressure bends the surface, its flow drags the small waves along
float2 Push = float2(0, 0);
float2 Whirl = float2(0, 0);
if (SimPlace.w > 0.0)
{
	float2 Uv = (Spot - SimPlace.xy) * SimPlace.z + 0.5;
	float2 Rim = min(Uv, 1.0 - Uv);
	float Inside = SimPlace.w * Lw.Soft(0.0, 0.15, min(Rim.x, Rim.y));
	if (Inside > 0.001)
	{
		// Never finer than a pixel, or the far part would sparkle
		float T = max(SimLook.w, sqrt(Pixel * PixelLong) * SimPlace.z);
		float4 Flow = Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv, 0);
		float4 Press = SimLook.x * float4(
			Texture2DSampleLevel(SimPress, SimPressSampler, Uv + float2(T, 0), 0).r, Texture2DSampleLevel(SimPress, SimPressSampler, Uv - float2(T, 0), 0).r,
			Texture2DSampleLevel(SimPress, SimPressSampler, Uv + float2(0, T), 0).r, Texture2DSampleLevel(SimPress, SimPressSampler, Uv - float2(0, T), 0).r);
		// The same soft limit that moves the surface
		Press *= lerp(1.0, WakeRise.y, step(Press, 0.0));
		Press *= SimRise.y / (SimRise.y + abs(Press));
		float2 Rise = (Press.xz - Press.yw) * SimRise.x * SimPlace.z / (2.0 * T);
		// Steep places are bent less, a wall of water would look like glass
		Slope -= Rise / (1.0 + length(Rise) * 1.6) * Inside;
		Push = Flow.xy * SimLook.y * Inside;
		// Only its eddies. The threads of the foam already lie where the ship left them, the whole flow would draw them away from there
		float B = 1500.0 * SimPlace.z;
		Whirl = (Flow.xy - 0.25 * (Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv + float2(B, 0), 0).xy + Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv - float2(B, 0), 0).xy
			+ Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv + float2(0, B), 0).xy + Texture2DSampleLevel(SimFlow, SimFlowSampler, Uv - float2(0, B), 0).xy)) * Inside;
	}
}
// Waves of the own ship and the smooth track of its propellers
float Track = 0.0, Arm = 0.0, Swell = 0.0;
if (WakePlace.w > 0.0)
{
	float2 Uv = (Spot - WakePlace.xy) * WakePlace.z + 0.5;
	if (min(Uv.x, Uv.y) > 0.0 && max(Uv.x, Uv.y) < 1.0)
	{
		float T = max(WakeLook.x, sqrt(Pixel * PixelLong) * WakePlace.z);
		float2 Rise = float2(
			Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv + float2(T, 0), 0).r - Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv - float2(T, 0), 0).r,
			Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv + float2(0, T), 0).r - Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv - float2(0, T), 0).r);
		float4 Own = Texture2DSampleLevel(WakeMap, WakeMapSampler, Uv, 0);
		// Looks steeper than it is, the wind waves would swallow it from above
		Rise *= lerp(WakeRise.y, WakeRise.x, Lw.Soft(-12.0, 12.0, Own.r)) * WakePlace.z / (2.0 * T) * WakeLook.y;
		Slope -= Rise / (1.0 + length(Rise));
		Track = saturate(Own.b * min(WakePlace.w, 1.0));
		Swell = Lw.Raise(Own.r, WakeRise.xy);
		Arm = clamp(Swell * WakeLook.z, -1.0, 1.0);
	}
}
// Cat's paws: gusts roughen the water in patches, taken from the slowly drifting foam texture
float2 Place = P.xy * FoamPlace.z + FoamPlace.xy;
float Patch = Texture2DSampleLevel(Foam, FoamSampler, Place / 16.0, 0).a * 0.6 + Texture2DSampleLevel(Foam, FoamSampler, Place.yx / 4.0, 0).a * 0.4;
float SmallAll = (0.0025 + 0.0036 * Wind) * lerp(0.45, 1.35, Patch) * lerp(0.7, 1.0, Shelter) * lerp(1.0, 0.35, max(Track, abs(Arm) * 0.7));
float Sigma = sqrt(SmallAll / 3.0);
float4 Layers[3] = { SmallA, SmallB, SmallC };
float4 Turns[3] = { TurnA, TurnB, TurnC };
float Froth = 0.0;
for (int L = 0; L < 3; ++L)
{
	float2 T = Turns[L].xy;
	float2 Q = float2((P.x - Push.x) * T.x + (P.y - Push.y) * T.y, -(P.x - Push.x) * T.y + (P.y - Push.y) * T.x) * Layers[L].z + Layers[L].xy;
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

// Surf: foam comes in bands towards the beach
float Deep = Under * max(Facing, 0.12);
float Band = 0.5 + 0.5 * sin(Deep * 0.035 + Time * 0.8 + Patch * 6.0);
float Surf = Under < 90000.0 ? Lw.Soft(150.0 + 110.0 * Shelter, 15.0, Deep) * lerp(0.35, 1.0, Band * Band) + Lw.Soft(28.0, 4.0, Deep) : 0.0;

float Amount = saturate(Cap + Surf * 0.95) * FoamAmount;
float Cloth = Web.r * 0.65 + Web2.r * 0.35;
// Little foam is torn into threads, much foam closes, but the pattern always stays visible
float Low = lerp(0.80, 0.08, pow(Amount, 0.55));
float White = Lw.Soft(Low, Low + 0.38, Cloth + (Web.g - 0.43) * 0.35) * Lw.Soft(0.02, 0.25, Amount);
White = max(White, Old * Web.g * 0.42 * FoamAmount);
// Far away one pixel covers the whole pattern, there only the share counts
White = lerp(White, Amount * 0.55 + Old * 0.12 * FoamAmount, saturate((FoamLevel - 3.0) / 4.0));

// Foam of the ship. Two pictures say how dense it is, see foam.hlsl: beside the hull, and behind the stern. Their cells are too large for the edge of the
// hull, there its measured shape counts. The look is the one of FluidNinja: a texture of threads, stirred by the eddies of its simulation, shows where the
// foam is dense enough, so that it tears into threads instead of fading
float2 Beside = Body.Local(Spot, Hull);
float Side = Body.Outside(HullShape, HullShapeSampler, Beside, Height + Swell - HullLean.x - dot(Beside, HullLean.yz), HullSpan);
float Reach = LaceLook.w * (1.0 + 1.5 * saturate(Arm));
float2 SideUv = (Spot - SidePlace.xy) * SidePlace.z + 0.5, TrailUv = (Spot - TrailPlace.xy) * TrailPlace.z + 0.5;
float2 SideRim = min(SideUv, 1.0 - SideUv), TrailRim = min(TrailUv, 1.0 - TrailUv);
float Thrown = SidePlace.w > 0.0 && min(SideRim.x, SideRim.y) > 0.0 ? Texture2DSampleLevel(SideFoam, SideFoamSampler, SideUv, 0).r * Lw.Soft(0.0, 0.08, min(SideRim.x, SideRim.y)) : 0.0;
float Churned = TrailPlace.w > 0.0 && min(TrailRim.x, TrailRim.y) > 0.0 ? Texture2DSampleLevel(TrailFoam, TrailFoamSampler, TrailUv, 0).r * Lw.Soft(0.0, 0.12, min(TrailRim.x, TrailRim.y)) : 0.0;
float Dense = 0.0, Shine = 0.0, Storm = LaceShare.z;
// A high wave of the ship breaks on its crest
float Break = Lw.Soft(42.0, 118.0, Swell);
if (max(LaceShare.x, TrailPlace.w) > 0.0 && (max(Thrown, Churned) > 0.05 || Break > 0.05 || Side < Reach * 3.0))
{
	float Fleck = Texture2DSampleLevel(Foam, FoamSampler, Place * 1.75 + 0.21, max(FoamLevel, 1.0)).a * 0.65 + Texture2DSampleLevel(Foam, FoamSampler, Place.yx * 0.4375, FoamLevel).a * 0.35;
	float Torn = lerp(0.5, 1.4, Fleck);
	// The sea wears the trail out: the older it is, the more it frays, and the waves gather what is left on their crests
	float Worn = saturate(lerp(1.7, 1.9, Storm) - 2.0 * Churned) * lerp(0.6, 1.0, Storm);
	float Frayed = lerp(Torn, lerp(lerp(-0.35, -0.45, Storm), lerp(2.5, 2.9, Storm), Fleck), Worn) * (1.0 + 0.2 * Storm * clamp(Height / max(sqrt(HeightAll) * 1.6, 20.0), -1.0, 1.0));
	// None inside of the ship, one could see it from its lower rooms
	float Out = Lw.Soft(-90.0, -30.0, Side);
	float2 Both = saturate(float2(max(max(Thrown * Torn, Break * lerp(lerp(0.6, -0.5, Storm), lerp(1.2, 1.75, Storm), Fleck)), 1.0 - 0.5 * max(Side, 0.0) / (Reach * lerp(0.35, 1.8, Fleck))), Churned * Frayed)) * Out;
	Dense = max(Both.x * min(LaceShare.x, 1.0), Both.y * min(TrailPlace.w, 1.0));
	float Much = LaceLook.x * max(pow(Both.x, LaceLook.y) * LaceShare.x, pow(Both.y, LaceLook.y) * TrailPlace.w * lerp(1.0, 0.8, Worn));
	// Of old foam only the threads are left
	float Sharp = LacePlace.w * (1.0 + Worn * Both.y / (Both.x + Both.y + 0.001));
	if (Much > 0.02)
	{
		float2 Pull = Whirl * LaceLook.z;
		Pull *= min(1.0, 0.35 / max(length(Pull), 0.001));
		float Step = max(3.0, sqrt(Pixel * PixelLong)) * LacePlace.z;
		float Level = clamp(log2(Step * LaceShare.y), 0.0, 9.0);
		// Smooth, or it would smear the threads
		float Late = Texture2DSampleLevel(Foam, FoamSampler, Place.yx * 0.4375, 6.0).a * 3.0;
		float3 Threads = float3(0, 0, 0);
		for (int K = 0; K < 2; ++K)
		{
			// Two pictures take turns, each one starts over while it can not be seen. Not everywhere at once, or one saw the whole foam pulse
			float Turn = frac(Time * 0.12 + 0.5 * K + Late);
			float2 Q = P.xy * LacePlace.z + LacePlace.xy - Pull * (Turn - 0.5);
			float2 Right = float2(Step, 0), Up = float2(0, Step);
			// Turned against each other, the pattern does not show its tiles
			if (K == 1)
			{
				Q = float2(0.6 * Q.x + 0.8 * Q.y, 0.6 * Q.y - 0.8 * Q.x) + float2(0.37, 0.61);
				Right = float2(0.6, -0.8) * Step;
				Up = float2(0.8, 0.6) * Step;
			}
			Threads += (1.0 - abs(2.0 * Turn - 1.0)) * float3(Texture2DSampleLevel(Lace, LaceSampler, Q, Level).r, Texture2DSampleLevel(Lace, LaceSampler, Q + Right, Level).r, Texture2DSampleLevel(Lace, LaceSampler, Q + Up, Level).r);
		}
		// Close to the eye the threads have bubbles
		float Bubbles = Texture2DSampleLevel(Foam, FoamSampler, (P.xy * LacePlace.z + LacePlace.xy - Pull * 0.2) * 4.0, clamp(log2(max(sqrt(Pixel * PixelLong) * LacePlace.z * 2048.0, 0.001)), 0.0, 9.0)).g;
		Threads = pow(max(Threads, 0.0001), Sharp) * (Much * lerp(0.45, 1.75, Bubbles));
		float Blurred = saturate((Level - 1.0) / 4.0);
		// Far away one pixel covers many threads, there their share counts
		White = max(White, lerp(saturate(Threads.x), 1.0 - exp(-Threads.x), Blurred));
		Shine = Threads.x / (1.0 + Threads.x);
		// Foam lies on the water, a few cm thick
		float3 Thick3 = Threads / (1.0 + Threads);
		float2 Bump = (Thick3.yz - Thick3.x) * 5.0 * LacePlace.z / Step;
		Slope -= Bump / (1.0 + 2.0 * length(Bump)) * (1.0 - Blurred);
	}
}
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
Lift = lerp(1.0, 0.7, Trough) + 0.9 * Crest * Crest + 0.8 * saturate(Cap) * FoamAmount + 0.7 * Dense * Dense + 0.8 * Track * (0.7 + 0.6 * Patch) + 0.6 * pow(WakeLook.y / 1.7, 1.6) * Arm * saturate(Arm + 0.5);
float Light = Texture2DSampleLevel(Foam, FoamSampler, Place * 5.0 + Slope * 0.4, 0).b * Texture2DSampleLevel(Foam, FoamSampler, Place.yx * 4.3 - Slope * 0.4 + Time * 0.013, 0).b;
Behind = lerp(1.0, 0.70 + 1.5 * Light, Lw.Soft(900.0, 60.0, Deep) * Lw.Soft(4000.0, 1200.0, Depth));
// The ground of the coast ends 30 m below the sea. In clear water one would see its edge, so the water closes before
Thick = 1.0 + 11.0 * Lw.Soft(900.0, 2700.0, Deep);
// The hull below the water gets the full sun from the engine and would shine as a green stripe. Not in shallow water, the ground shines there as well
float Close = Lw.Soft(1800.0, 200.0, Side) * HullLean.w;
Thick += 5.0 * Close;
Behind *= 1.0 - 0.88 * Close;
// The engine lights the water inside with the full sun, no matter how low it stands. A flat sun would make the sea glow. The only way to turn
// the sun down, but not the sky, is the phase function: this looks for the g whose value is that of an even glow times Share.
float Up = saturate(SunWay.z);
float Share = Up * lerp(0.55, 1.0, saturate(Up * 3.0));
// It also knows no clouds in front of the sun. This is the cover of the cloud material, looked up where the light comes through
float2 Toward = SunWay.xy / max(SunWay.z, 0.12) * CloudSky.y;
float4 M = Texture2DSampleLevel(Map, MapSampler, (P.xy + Toward) * MapPlace.w + MapPlace.xy, 0);
float Edge = lerp(0.96, 0.36, CloudSky.x);
float Cover = max(Lw.Soft(Edge - 0.15, Edge + 0.15, saturate(M.r + (M.a - 0.5) * 0.35)), Lw.Soft(0.74, 0.95, CloudSky.x));
Share = clamp(Share * (1.0 - CloudSky.z * Lw.Soft(0.15, 0.85, Cover) * step(0.01, CloudSky.x)), 0.015, 1.0);
// Without sun nothing below the surface shines, no ground and no dolphin
Behind *= lerp(0.6, 1.0, saturate(Share * 2.0));
float Turn = -dot(SunWay, refract(-Eyeward, WorldNormal, 0.75));
float Bend = 1.0 + Share * Turn * Turn;
float K = saturate((sqrt(max(Share * Share * Turn * Turn + Bend * (1.0 - Share), 0.0)) - Share * Turn) / Bend);
// k = 1.55 g - 0.55 g^3 in the engine
Phase = K / 1.55;
for (int G = 0; G < 4; ++G) Phase -= (Phase * (1.55 - 0.55 * Phase * Phase) - K) / max(1.55 - 1.65 * Phase * Phase, 0.05);
Phase = clamp(Phase, 0.0, 0.965);
// Thin foam lets the water through, thick foam is white
return lerp(float3(0.82, 0.86, 0.88), float3(0.50, 0.58, 0.61), saturate(Dense * 4.0) * saturate(1.0 - Shine * 1.25));
