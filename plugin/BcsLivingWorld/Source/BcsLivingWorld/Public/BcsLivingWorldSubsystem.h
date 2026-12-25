#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "BcsLivingWorldSubsystem.generated.h"

class ABcsLivingWorldActor;

/** Starts the living world with the game in every level with a world system or an ocean. Nothing has to be placed in the level. */
UCLASS()
class BCSLIVINGWORLD_API UBcsLivingWorldSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	UFUNCTION(BlueprintPure, Category="Living World")
	ABcsLivingWorldActor* GetLivingWorld() const { return LivingWorld; }

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	UPROPERTY(Transient)
	TObjectPtr<ABcsLivingWorldActor> LivingWorld;
};
