#include "BcsOwnBuilding.h"

#include "BcsLivingWorldLog.h"
#include "Engine/StaticMesh.h"

void UBcsOwnBuilding::LogBuilding() const
{
#if !UE_BUILD_SHIPPING
	const FVector Size = House.Mesh ? House.Mesh->GetBounds().BoxExtent * 2.0 * House.Scale : FVector::ZeroVector;
	UE_LOG(LogBcsLivingWorld, Display, TEXT("  %s: %s, %.1f x %.1f x %.1f m, turned by %.0f degrees, takes away %d more houses, at %.5f %.5f"), *Building.ToString(), House.Mesh ? *House.Mesh->GetName() : TEXT("nothing"), Size.X / 100.0, Size.Y / 100.0, Size.Z / 100.0, House.Yaw, House.Others.Num(), Latitude, Longitude);
#endif
}
