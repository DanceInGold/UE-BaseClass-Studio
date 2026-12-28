// Own textures of a surface instead of the calculated one, see textures.py. Part of building.hlsl.
// In: Region (0 none, else its number + 1), World (cm, repeats after 1 km), SurfaceColor, SurfaceDetail (arrays), SurfaceList, OwnTextures (0 or 1)
if (Region * OwnTextures > 0.5 && Kind < 32)
{
	int3 Fit = (int3)round(SurfaceList.Load(int3(Kind, (int)Region - 1, 0)).rgb * 255.0);
	if (Fit.z > 0)
	{
		// The same house always finds the same set, near and far away, where only eight bits of its number are left
		int Pick = Fit.x + Fit.y * 256 + min((int)(Lw.Hash(float2(round(House * 255.0) + 3.0, Kind + 5.0)) * Fit.z), Fit.z - 1);
		int Set = (int)round(SurfaceList.Load(int3(Pick % 64, 17 + Pick / 64, 0)).r * 255.0);
		int3 Look = (int3)round(SurfaceList.Load(int3(Set, 16, 0)).rgb * 255.0);
		float Tile = max(Look.x + Look.y * 256, 20);
		// In the world, so that nothing breaks off between two modules. From outside the picture stands upright and is not mirrored
		float3 Right = -Along / Tile, Down = -Upward / Tile;
		float2 At = float2(dot(World, Right), dot(World, Down));
		// Size of a pixel on this wall. Calculated, because Nanite does not know its neighbours
		float3 Ray = normalize(Parameters.CameraVector);
		float Slant = dot(Ray, N);
		Slant = (Slant < 0.0 ? -1.0 : 1.0) * max(abs(Slant), 0.04);
		float Pixel = clamp(2.0 * Depth * View.ViewSizeAndInvSize.z / max(abs(View.ViewToClip[0][0]), 0.0001), 0.001, 20000.0) * View.MaterialTextureDerivativeMultiply;
		float3 StepX = (View.ViewRight - Ray * (dot(View.ViewRight, N) / Slant)) * Pixel;
		float3 StepY = (View.ViewUp - Ray * (dot(View.ViewUp, N) / Slant)) * Pixel;
		float2 GradX = float2(dot(StepX, Right), dot(StepX, Down)), GradY = float2(dot(StepY, Right), dot(StepY, Down));
		float3 Painted = SurfaceColor.SampleGrad(SurfaceColorSampler, float3(At, Set), GradX, GradY).rgb;
		float4 Detail = SurfaceDetail.SampleGrad(SurfaceDetailSampler, float3(At, Set), GradX, GradY);
		// Grey textures get the color of the house
		if (Look.z > 0) Painted *= (Kind == 3 ? Paint : Kind == 12 || Kind == 18 ? Accent * 1.6 : Render) / 0.75;
		Color = Painted;
		R = Detail.b;
		M = Detail.a;
		float2 Lean = Detail.rg * 2.0 - 1.0;
		Bump = (-Along * Lean.x - Upward * Lean.y) / max(sqrt(saturate(1.0 - dot(Lean, Lean))), 0.2);
		Here.y = 0.0;
	}
}
