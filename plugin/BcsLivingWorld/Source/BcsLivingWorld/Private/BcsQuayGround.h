// Invisible boxes below the paving of a quay: feet, ships and line traces meet the edge exactly where it is seen. The terrain
// alone cannot carry there, its vertices are too far apart. show Collision makes them visible.
#pragma once

#include "Components/PrimitiveComponent.h"
#include "CoreMinimal.h"
#include "BcsQuayGround.generated.h"

class UBodySetup;

UCLASS(NotBlueprintable, Transient)
class UBcsQuayGround : public UPrimitiveComponent
{
	GENERATED_BODY()

public:
	/** Call before RegisterComponent. Location: middle of the upper side in the space of the component. Scale: size along X, Y and Z in cm. */
	void SetBoxes(const TArray<FTransform>& Boxes);

	virtual UBodySetup* GetBodySetup() override;
	virtual FBoxSphereBounds CalcBounds(const FTransform& LocalToWorld) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<UBodySetup> Body;

	FBox Extent = FBox(ForceInit);
};
