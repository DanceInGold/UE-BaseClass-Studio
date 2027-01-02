#include "BcsQuayGround.h"

#include "PhysicsEngine/BodySetup.h"

void UBcsQuayGround::SetBoxes(const TArray<FTransform>& Boxes)
{
	Body = NewObject<UBodySetup>(this, NAME_None, RF_Transient);
	Body->CollisionTraceFlag = CTF_UseSimpleAsComplex;
	Body->bNeverNeedsCookedCollisionData = true;
	Extent = FBox(ForceInit);
	for (const FTransform& Box : Boxes)
	{
		const FVector Size = Box.GetScale3D();
		FKBoxElem Element(static_cast<float>(Size.X), static_cast<float>(Size.Y), static_cast<float>(Size.Z));
		Element.Center = Box.GetLocation() - FVector(0.0, 0.0, Size.Z * 0.5);
		Element.Rotation = Box.GetRotation().Rotator();
		Body->AggGeom.BoxElems.Add(Element);
		const double Reach = FMath::Sqrt(Size.X * Size.X + Size.Y * Size.Y) * 0.5;
		Extent += Element.Center - FVector(Reach, Reach, Size.Z * 0.5);
		Extent += Element.Center + FVector(Reach, Reach, Size.Z * 0.5);
	}
	SetMobility(EComponentMobility::Movable);
	SetCollisionProfileName(TEXT("BlockAll"));
	SetGenerateOverlapEvents(false);
	SetCanEverAffectNavigation(false);
	SetCastShadow(false);
	// Tells the world system that nobody who stands here is on a ship
	ComponentTags.AddUnique(TEXT("BcsGround"));
	// The crew character only collides with meshes that have this tag
	ComponentTags.AddUnique(TEXT("CrewCollision"));
}

UBodySetup* UBcsQuayGround::GetBodySetup()
{
	return Body;
}

FBoxSphereBounds UBcsQuayGround::CalcBounds(const FTransform& LocalToWorld) const
{
	return FBoxSphereBounds(Extent.IsValid ? Extent : FBox(FVector::ZeroVector, FVector::ZeroVector)).TransformBy(LocalToWorld);
}
