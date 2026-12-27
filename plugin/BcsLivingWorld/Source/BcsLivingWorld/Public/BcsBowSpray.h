#pragma once

#include "BcsLivingBowWave.h"
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "BcsBowSpray.generated.h"

class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/**
 * Spray at a bow, all drops fly on the graphics card. The bow wave uses it for the spray of a ship that sails and for impacts. Blueprints can build on it,
 * e.g. to add a sound, or replace it by an actor of their own. It runs by itself: when the bow wave is switched off, the drops still fall.
 */
UCLASS(Blueprintable)
class BCSLIVINGWORLD_API ABcsBowSpray : public AActor
{
	GENERATED_BODY()

public:
	ABcsBowSpray();

	virtual void Tick(float DeltaSeconds) override;

	/** Spray that goes on as long as the ship sails. */
	void StartSailing(UBcsLivingBowWave* From);
	/** Water thrown up once, 0 to 1 for each side. */
	void StartImpact(UBcsLivingBowWave* From, double Right, double Left);

	/** No new drops, the last ones still fall. */
	UFUNCTION(BlueprintCallable, Category="Spray")
	void FadeOut();

	/** Writes age, height and amount to the log. */
	UFUNCTION(BlueprintCallable, Category="Spray")
	void LogBowSpray() const;

private:
	UPROPERTY(VisibleAnywhere, Category="Spray")
	TObjectPtr<UStaticMeshComponent> Drops;
	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> Material;
	TWeakObjectPtr<UBcsLivingBowWave> Source;
	FBcsBowLook Look;
	bool bOnce = false;
	/** Seconds since the start, for spray that goes on counted in flights, see SprayFlight. */
	double Clock = 0.0;
	double Height = 0.0;
	double Amount = 0.0;
	double Right = 1.0;
	double Left = 1.0;
	bool bEnds = false;
	/** Clock of the last new drop, 0 while there is no last one. */
	double LastDrop = 0.0;

	bool Start(UBcsLivingBowWave* From);
	void Draw();
};
