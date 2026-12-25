// In: Corner (uv0), Rand, State (amount, snow, daylight, time), Depth (cm), Air (average light of the sky). Out: light, Cover (opacity)
float Snowy = frac(Rand * 7.31) < State.y ? 1.0 : 0.0;
float2 Q = Corner * 2.0 - 1.0;
float Drop = (1.0 - Q.x * Q.x) * Lw.Soft(0.0, 0.25, Corner.y) * Lw.Soft(1.0, 0.55, Corner.y);
float Flake = Lw.Soft(1.0, 0.35, length(Q));
float Fade = Lw.Soft(25.0, 110.0, Depth) * Lw.Soft(1000.0, 650.0, Depth);
Cover = lerp(Drop * 0.26, Flake * 0.85, Snowy) * Fade;
return Air * lerp(1.15, 1.0, Snowy);
