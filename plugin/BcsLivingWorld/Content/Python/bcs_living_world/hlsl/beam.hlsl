// Light of a lighthouse in the air. In: Uv (x from the lamp outward), Glow, Look (how much the side of the cone is seen from the side). Out: light
float Out = Uv.x;
float Near = Lw.Soft(0.0, 0.004, Out);
return float3(1.0, 0.90, 0.70) * Glow * Near * pow(1.0 - Out, 1.6) / (1.0 + Out * 14.0) * pow(saturate(Look), 1.7);
