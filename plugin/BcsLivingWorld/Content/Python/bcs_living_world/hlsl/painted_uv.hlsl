// Where the pictures of an own material lie, see paint.py.
// In: Uv, Info.x (1 where Uv counts in metres, 0 where it is that of the model), Part.y (0 dark inside, 1 in the open), Data.z (region + wear), VertexNormal, World (cm, repeats after 1 km), Size (m)
// Out: place in the picture, Shade, Across and Down (axes of the picture in the world), OnWorld (1 where they count)
Shade = Part.y;
float3 N = normalize(VertexNormal);
// The same axes as in building.hlsl. From outside the picture stands upright and is not mirrored
float3 Along = abs(N.z) > 0.97 ? float3(1, 0, 0) : normalize(cross(float3(0, 0, 1), N));
Across = -Along;
Down = -cross(N, Along);
// In the world, so that the pattern does not start again on every module. Region 0 is everything that moves, there it stays on the model
OnWorld = Info.x > 0.5 && Data.z >= 1.0 ? 1.0 : 0.0;
float Tile = max(Size, 0.01);
return OnWorld > 0.5 ? float2(dot(World, Across), dot(World, Down)) / (Tile * 100.0) : Info.x > 0.5 ? Uv / Tile : Uv;
