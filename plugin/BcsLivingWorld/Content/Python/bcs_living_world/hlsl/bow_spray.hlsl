// Look of one puff of spray: single drops in the middle of fine mist. In: Corner, SeedA, Life (0 to 1). The light comes from the scene. Out: base color, Cover (opacity)
float2 Q = (Corner - 0.5) * 2.0;
float Away = length(Q);
float2 P = Corner * float2(5.0, 6.0) + SeedA * 37.0;
float Grain = Lw.Fbm(P + float2(0.0, -2.0 * Life));
float Drops = Lw.Soft(0.60, 0.85, Lw.Noise(P * 4.0 + 11.0)) * Lw.Soft(1.0, 0.4, Away);
float Mist = Lw.Soft(0.25 + 0.35 * Life, 0.85, Grain * Lw.Soft(1.0, 0.1, Away) * 1.7);
Cover = saturate((Mist * 0.09 + Drops * lerp(0.55, 0.18, Life)) * Lw.Soft(0.0, 0.06, Life) * Lw.Soft(1.0, 0.35, Life));
return float3(0.86, 0.89, 0.91) * lerp(0.85, 1.0, Grain);
