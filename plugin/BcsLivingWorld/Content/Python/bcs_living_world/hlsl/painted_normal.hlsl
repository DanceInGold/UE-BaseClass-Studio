// The normal map in the world. Lean: what the picture says, green points down the picture (DirectX). Rest see painted_uv.hlsl
float3 N = normalize(VertexNormal);
return OnWorld > 0.5 ? normalize(Across * Lean.x + Down * Lean.y + N * Lean.z) : normalize(mul(Lean, Parameters.TangentToWorld));
