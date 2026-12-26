// Spray of a jump (kind 0) and the breath of a whale (kind 1). In: Uv, Part (random), Data (age 0 to 1, kind), Air (average light of the sky). Out: light, Cover (opacity)
float Age = Data.x;
float2 Q = float2(Uv.x * 2.0 - 1.0, Uv.y);
float Rise = Data.y > 0.5 ? saturate(Age * 3.5) : sin(saturate(Age * 1.15) * 3.14159);
float Wide = Data.y > 0.5 ? lerp(0.10, 0.75, Q.y) * (0.6 + 0.7 * Age) : lerp(0.35, 1.0, Q.y) * (0.5 + 0.6 * Age);
float Shape = Lw.Soft(1.0, 0.15, abs(Q.x) / max(Wide, 0.02)) * Lw.Soft(max(Rise, 0.02), Rise * 0.35, Q.y);
float Grain = Lw.Fbm(float2(Uv.x * 9.0 + Part.x * 31.0, Uv.y * 7.0 - Age * 2.6));
float Drops = Lw.Noise(float2(Uv.x * 46.0 + Part.x * 17.0, Uv.y * 38.0 - Age * 7.0));
float Body = Data.y > 0.5 ? Lw.Soft(0.25, 0.75, Grain) * 0.55 : Lw.Soft(0.35, 0.7, Grain * 0.6 + Drops * 0.5);
Cover = saturate(Shape * Body * Lw.Soft(1.0, 0.55, Age)) * (Age > 0.0 && Age < 1.0 ? 1.0 : 0.0);
return Air * 1.9;
