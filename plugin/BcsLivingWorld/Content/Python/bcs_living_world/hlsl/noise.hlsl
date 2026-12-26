// Helpers of all materials. build.py puts this text in front of the other files inside one Custom node.
struct FLw
{
	float Hash(float2 P) { P = frac(P * float2(0.1031, 0.1137)); P += dot(P, P.yx + 33.33); return frac((P.x + P.y) * P.x * 7.13); }
	float Hash3(float3 P) { P = frac(P * 0.1031); P += dot(P, P.yzx + 33.33); return frac((P.x + P.y) * P.z); }
	float Noise(float2 P)
	{
		float2 I = floor(P), F = frac(P);
		F = F * F * (3.0 - 2.0 * F);
		return lerp(lerp(Hash(I), Hash(I + float2(1, 0)), F.x), lerp(Hash(I + float2(0, 1)), Hash(I + float2(1, 1)), F.x), F.y);
	}
	float Fbm(float2 P) { return Noise(P) * 0.5 + Noise(P * 2.03 + 7.1) * 0.27 + Noise(P * 4.1 + 3.7) * 0.15 + Noise(P * 8.3 + 1.3) * 0.08; }
	float Pick(float A, float B, float X) { return saturate((X - A) / (B - A)); }
	float Soft(float A, float B, float X) { float T = saturate((X - A) / (B - A)); return T * T * (3.0 - 2.0 * T); }
	// Water above and below its level is scaled on its own, with a soft change between both. In cm
	float Raise(float Height, float2 UpDown) { return Height * lerp(UpDown.y, UpDown.x, Soft(-12.0, 12.0, Height)); }
};
FLw Lw;
