// Beats the wings, swings the tail. In: Info (kind, place on the wing or along the body), Sea (0 bird, 1 dolphin or whale), Data (phase, 1/beat time, glide share, half span or length in cm), Up, Side (axes of the animal in the world), Time. Out: offset in cm
const float Turn = 6.2831853;
float Beat = Time * Data.y + Data.x;
if (Sea < 0.5)
{
	float W = abs(Info.y);
	if (W < 0.001) return float3(0, 0, 0);
	// Some strokes, then a long glide with the wings held up a little
	float Pause = Lw.Soft(0.0, 0.25, frac(Beat * 0.115 + Data.x * 3.0) - Data.z) * Lw.Soft(1.0, 0.85, frac(Beat * 0.115 + Data.x * 3.0));
	float Angle = lerp(0.10 + 0.03 * sin(Time * 1.7 + Data.x * 20.0), 0.62 * sin(Turn * Beat) + 0.12, Pause);
	// The hand follows the arm a little later
	float Hand = lerp(0.0, 0.42 * sin(Turn * Beat - 1.1), Pause) * saturate(W * 1.8 - 0.7);
	float Reach = W * Data.w;
	float Bent = Angle + Hand;
	return Up * (sin(Bent) * Reach) - Side * (sign(Info.y) * Reach * (1.0 - cos(Bent)));
}
float Along = Info.y;
float Swing = sin(Turn * (Beat - Along * 0.55));
float Reach2 = lerp(0.0, 0.085, Along * Along) - 0.012 * (1.0 - Along);
return Up * (Swing * Reach2 * Data.w);
