// Turns opacity into dots that change with every frame, the anti-aliasing blends them. So the sheet stays an ordinary solid surface: it gets the shadow of
// the ship, and the sea is drawn right in front of and behind it. In: Cover (0 to 1). Out: opacity mask, clipped at 0.5
float Dice = frac(52.9829189 * frac(dot(floor(Parameters.SvPosition.xy) + 5.588238 * float(View.StateFrameIndexMod8), float2(0.06711056, 0.00583715))));
return Cover - Dice + 0.5;
