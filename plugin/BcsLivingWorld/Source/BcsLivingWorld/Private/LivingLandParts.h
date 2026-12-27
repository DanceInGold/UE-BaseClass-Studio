// Small helpers for everything that stands on land
#pragma once

#include "Components/PrimitiveComponent.h"
#include "CoreMinimal.h"

#include <string>

namespace BcsLivingLand
{
	inline double DistanceTo(const UPrimitiveComponent* Component, const FVector& Location)
	{
		const FBox Box = Component->Bounds.GetBox();
		const double X = FMath::Max3(Box.Min.X - Location.X, 0.0, Location.X - Box.Max.X);
		const double Y = FMath::Max3(Box.Min.Y - Location.Y, 0.0, Location.Y - Box.Max.Y);
		return FMath::Sqrt(X * X + Y * Y);
	}

	inline FString ToString(const std::string& Text)
	{
		return FString(ANSI_TO_TCHAR(Text.c_str()));
	}

	template <typename MeshType>
	void DestroyAll(TArray<TWeakObjectPtr<MeshType>>& Meshes)
	{
		for (const TWeakObjectPtr<MeshType>& Mesh : Meshes)
		{
			if (Mesh.IsValid())
			{
				Mesh->DestroyComponent();
			}
		}
		Meshes.Reset();
	}
}
